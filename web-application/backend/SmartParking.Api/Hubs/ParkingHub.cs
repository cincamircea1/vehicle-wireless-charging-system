using Microsoft.AspNetCore.SignalR;
using SmartParking.Api.Models;

namespace SmartParking.Api.Hubs;

/// <summary>
/// SignalR hub that pushes parking updates to all connected web clients in real-time.
/// </summary>
public class ParkingHub : Hub
{
    private readonly ILogger<ParkingHub> _logger;

    public ParkingHub(ILogger<ParkingHub> logger)
    {
        _logger = logger;
    }

    /// <summary>Push a full parking snapshot to all connected clients.</summary>
    public async Task SendUpdate(ParkingSnapshot snapshot)
    {
        await Clients.All.SendAsync("ParkingUpdate", snapshot);
    }

    public override async Task OnConnectedAsync()
    {
        _logger.LogInformation("Web client connected: {Id}", Context.ConnectionId);

        // Send an empty initial snapshot so the frontend shows the dashboard immediately
        var initial = new ParkingSnapshot
        {
            CarCount = 0,
            Spot1 = new SpotData { Occupied = false, Actuator = "raised", Charging = "DISABLED" },
            Spot2 = new SpotData { Occupied = false, Actuator = "raised", Charging = "DISABLED" },
            Temperature = 0,
            Humidity = 0,
            Timestamp = DateTime.UtcNow
        };
        await Clients.Caller.SendAsync("ParkingUpdate", initial);

        await base.OnConnectedAsync();
    }

    public override async Task OnDisconnectedAsync(Exception? exception)
    {
        _logger.LogInformation("Web client disconnected: {Id}", Context.ConnectionId);
        await base.OnDisconnectedAsync(exception);
    }
}
