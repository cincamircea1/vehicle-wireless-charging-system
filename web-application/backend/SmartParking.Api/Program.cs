using Microsoft.AspNetCore.SignalR;
using SmartParking.Api.Hubs;
using SmartParking.Api.Models;
using SmartParking.Api.Services;

var builder = WebApplication.CreateBuilder(args);

builder.Services.AddSignalR();
builder.Services.AddHostedService<MqttService>();
builder.Services.AddCors(options =>
{
    options.AddDefaultPolicy(policy =>
    {
        policy.WithOrigins("http://localhost:5173", "http://localhost:3000")
              .AllowAnyHeader()
              .AllowAnyMethod()
              .AllowCredentials();
    });
});

// Shared state (updated by simulator, overridden by manual commands)
var state = new ParkingSnapshot
{
    Spot1 = new SpotData { Occupied = false, Actuator = "raised", Charging = "DISABLED" },
    Spot2 = new SpotData { Occupied = false, Actuator = "raised", Charging = "DISABLED" },
};
var stateLock = new object();

var app = builder.Build();

app.UseCors();
app.MapHub<ParkingHub>("/hubs/parking");

app.MapGet("/", () => "Smart Parking API running.");

// ── Simulator pushes data here ───────────────────────────────────────────────
app.MapPost("/api/push", async (ParkingSnapshot snapshot, IHubContext<ParkingHub> hub) =>
{
    lock (stateLock)
    {
        state.CarCount = snapshot.CarCount;
        state.Temperature = snapshot.Temperature;
        state.Humidity = snapshot.Humidity;
        state.Spot1 = snapshot.Spot1;
        state.Spot2 = snapshot.Spot2;
        state.Timestamp = DateTime.UtcNow;
    }
    await hub.Clients.All.SendAsync("ParkingUpdate", state);
    return Results.Ok(new { received = true });
});

// ── Manual control: charging ON/OFF ──────────────────────────────────────────
app.MapPost("/api/spot/{spot}/charge", async (int spot, ChargeCommand cmd, IHubContext<ParkingHub> hub) =>
{
    lock (stateLock)
    {
        var s = spot == 1 ? state.Spot1 : state.Spot2;
        if (cmd.Action == "start")
        {
            s.Charging = "ENABLED";
            s.Current = 0.45f;
        }
        else
        {
            s.Charging = "DISABLED";
            s.Current = 0f;
        }
        state.Timestamp = DateTime.UtcNow;
    }
    await hub.Clients.All.SendAsync("ParkingUpdate", state);
    return Results.Ok(state);
});

// ── Manual control: actuator lower/raise ─────────────────────────────────────
app.MapPost("/api/spot/{spot}/actuator", async (int spot, ActuatorCommand cmd, IHubContext<ParkingHub> hub) =>
{
    lock (stateLock)
    {
        var s = spot == 1 ? state.Spot1 : state.Spot2;
        s.Actuator = cmd.Action == "lower" ? "lowered" : "raised";
        if (cmd.Action == "lower") s.Occupied = true;
        else s.Occupied = false;
        state.Timestamp = DateTime.UtcNow;
    }
    await hub.Clients.All.SendAsync("ParkingUpdate", state);
    return Results.Ok(state);
});

app.Run();

// ── Command DTOs ─────────────────────────────────────────────────────────────
record ChargeCommand(string Action);      // "start" | "stop"
record ActuatorCommand(string Action);    // "lower" | "raise"
