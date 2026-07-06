using System.Text.Json;
using MQTTnet;
using MQTTnet.Client;
using Microsoft.AspNetCore.SignalR;
using SmartParking.Api.Hubs;
using SmartParking.Api.Models;

namespace SmartParking.Api.Services;

/// <summary>
/// Subscribes to MQTT topics and forwards parsed data to the SignalR hub.
/// Also stores the latest snapshot in memory for HTTP polling fallback.
/// </summary>
public class MqttService : BackgroundService
{
    private readonly ILogger<MqttService> _logger;
    private readonly IHubContext<ParkingHub> _hubContext;
    private readonly IConfiguration _config;
    private ParkingSnapshot _latest = new();

    // Public accessor for HTTP fallback
    public ParkingSnapshot Latest => _latest;

    public MqttService(ILogger<MqttService> logger, IHubContext<ParkingHub> hubContext, IConfiguration config)
    {
        _logger = logger;
        _hubContext = hubContext;
        _config = config;
    }

    protected override async Task ExecuteAsync(CancellationToken stoppingToken)
    {
        var host = _config["Mqtt:Host"] ?? "broker.hivemq.com";
        var port = _config.GetValue<int>("Mqtt:Port", 8883);
        var username = _config["Mqtt:Username"] ?? "";
        var password = _config["Mqtt:Password"] ?? "";
        var useTls = _config.GetValue<bool>("Mqtt:Tls", true);

        var factory = new MqttFactory();
        using var client = factory.CreateMqttClient();

        var optionsBuilder = new MqttClientOptionsBuilder()
            .WithTcpServer(host, port)
            .WithClientId("smart-parking-backend")
            .WithCleanSession();

        if (useTls)
            optionsBuilder.WithTls(o => o.UseTls = true);

        if (!string.IsNullOrEmpty(username))
            optionsBuilder.WithCredentials(username, password);

        var options = optionsBuilder.Build();

        client.ApplicationMessageReceivedAsync += e =>
        {
            var topic = e.ApplicationMessage.Topic;
            var payload = System.Text.Encoding.UTF8.GetString(e.ApplicationMessage.PayloadSegment);

            try { HandleMessage(topic, payload); }
            catch (Exception ex) { _logger.LogWarning(ex, "Failed to parse MQTT message"); }

            return Task.CompletedTask;
        };

        try
        {
            await client.ConnectAsync(options, stoppingToken);
            _logger.LogInformation("MQTT connected to {Host}:{Port}", host, port);

            // Subscribe to all smart-parking topics
            await client.SubscribeAsync("smart-parking/#", MQTTnet.Protocol.MqttQualityOfServiceLevel.AtMostOnce, stoppingToken);
            _logger.LogInformation("Subscribed to smart-parking/#");
        }
        catch (Exception ex)
        {
            _logger.LogWarning(ex, "MQTT connection failed — backend will run without live data");
        }

        // Keep alive
        while (!stoppingToken.IsCancellationRequested)
        {
            await Task.Delay(5000, stoppingToken);
        }
    }

    private void HandleMessage(string topic, string payload)
    {
        switch (topic)
        {
            case "smart-parking/system/car-count":
                if (int.TryParse(payload, out var count)) _latest.CarCount = count;
                break;
            case "smart-parking/system/status":
                TryParseJson(payload);
                break;
            // Individual topics
            case "smart-parking/spot/1/occupied":     _latest.Spot1.Occupied = payload == "true"; break;
            case "smart-parking/spot/1/actuator":      _latest.Spot1.Actuator = payload; break;
            case "smart-parking/spot/1/voltage":       _latest.Spot1.Voltage = double.TryParse(payload, out var v1) ? v1 : 0; break;
            case "smart-parking/spot/1/current":       _latest.Spot1.Current = double.TryParse(payload, out var c1) ? c1 : 0; break;
            case "smart-parking/spot/1/battery-percent": _latest.Spot1.BatteryPercent = int.TryParse(payload, out var bp1) ? bp1 : 0; break;
            case "smart-parking/spot/1/charging":      _latest.Spot1.Charging = payload; break;
            case "smart-parking/spot/2/occupied":     _latest.Spot2.Occupied = payload == "true"; break;
            case "smart-parking/spot/2/actuator":      _latest.Spot2.Actuator = payload; break;
            case "smart-parking/spot/2/voltage":       _latest.Spot2.Voltage = double.TryParse(payload, out var v2) ? v2 : 0; break;
            case "smart-parking/spot/2/current":       _latest.Spot2.Current = double.TryParse(payload, out var c2) ? c2 : 0; break;
            case "smart-parking/spot/2/battery-percent": _latest.Spot2.BatteryPercent = int.TryParse(payload, out var bp2) ? bp2 : 0; break;
            case "smart-parking/spot/2/charging":      _latest.Spot2.Charging = payload; break;
            case "smart-parking/environment/temperature": _latest.Temperature = double.TryParse(payload, out var t) ? t : 0; break;
            case "smart-parking/environment/humidity":    _latest.Humidity = double.TryParse(payload, out var h) ? h : 0; break;
        }

        _latest.Timestamp = DateTime.UtcNow;
        _ = _hubContext.Clients.All.SendAsync("ParkingUpdate", _latest);
    }

    private void TryParseJson(string payload)
    {
        try
        {
            var doc = JsonDocument.Parse(payload);
            var root = doc.RootElement;

            if (root.TryGetProperty("carCount", out var cc)) _latest.CarCount = cc.GetInt32();
            if (root.TryGetProperty("temperature", out var te)) _latest.Temperature = te.GetDouble();
            if (root.TryGetProperty("humidity", out var hu)) _latest.Humidity = hu.GetDouble();

            ParseSpot(root, "spot1", _latest.Spot1);
            ParseSpot(root, "spot2", _latest.Spot2);
        }
        catch { /* ignore malformed JSON */ }
    }

    private static void ParseSpot(JsonElement root, string key, SpotData spot)
    {
        if (!root.TryGetProperty(key, out var s)) return;
        if (s.TryGetProperty("occupied", out var o)) spot.Occupied = o.GetBoolean();
        if (s.TryGetProperty("actuator", out var a)) spot.Actuator = a.GetString() ?? "raised";
        if (s.TryGetProperty("voltage", out var v)) spot.Voltage = v.GetDouble();
        if (s.TryGetProperty("current", out var c)) spot.Current = c.GetDouble();
        if (s.TryGetProperty("batteryPercent", out var bp)) spot.BatteryPercent = bp.GetInt32();
        if (s.TryGetProperty("charging", out var ch)) spot.Charging = ch.GetString() ?? "DISABLED";
    }
}
