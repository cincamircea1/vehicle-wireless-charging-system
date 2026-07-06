namespace SmartParking.Api.Models;

/// <summary>Data for a single parking spot.</summary>
public class SpotData
{
    public bool Occupied { get; set; }
    public string Actuator { get; set; } = "raised";
    public double Voltage { get; set; }
    public double Current { get; set; }
    public int BatteryPercent { get; set; }
    public string Charging { get; set; } = "DISABLED";
}

/// <summary>Full system snapshot published by the charging-system firmware.</summary>
public class ParkingSnapshot
{
    public int CarCount { get; set; }
    public SpotData Spot1 { get; set; } = new();
    public SpotData Spot2 { get; set; } = new();
    public double Temperature { get; set; }
    public double Humidity { get; set; }
    public DateTime Timestamp { get; set; } = DateTime.UtcNow;
}
