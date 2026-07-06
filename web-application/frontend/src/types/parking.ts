export interface SpotData {
  occupied: boolean;
  actuator: string;
  voltage: number;
  current: number;
  batteryPercent: number;
  charging: string;
}

export interface ParkingSnapshot {
  carCount: number;
  spot1: SpotData;
  spot2: SpotData;
  temperature: number;
  humidity: number;
  timestamp: string;
}
