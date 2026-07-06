import { useRef } from 'react';
import type { ParkingSnapshot } from '../types/parking';

export interface DataPoint {
  time: string;
  voltage1: number;  voltage2: number;
  ocv1: number;      ocv2: number;
  current1: number;  current2: number;
  power1: number;    power2: number;
  battery1: number;  battery2: number;
  temperature: number;
  humidity: number;
}

const MAX_POINTS = 30;
const R_OHM = 0.09; // typical 18650 internal resistance

export function useHistory() {
  const pointsRef = useRef<DataPoint[]>([]);

  const addSnapshot = (snapshot: ParkingSnapshot) => {
    const time = new Date(snapshot.timestamp).toLocaleTimeString('ro-RO', { hour: '2-digit', minute: '2-digit', second: '2-digit' });
    const s1 = snapshot.spot1;
    const s2 = snapshot.spot2;
    const point: DataPoint = {
      time,
      voltage1: s1.voltage,     voltage2: s2.voltage,
      ocv1: s1.voltage - s1.current * R_OHM,  ocv2: s2.voltage - s2.current * R_OHM,
      current1: s1.current,     current2: s2.current,
      power1: s1.voltage * s1.current,  power2: s2.voltage * s2.current,
      battery1: s1.batteryPercent,      battery2: s2.batteryPercent,
      temperature: snapshot.temperature,
      humidity: snapshot.humidity,
    };
    pointsRef.current = [...pointsRef.current, point].slice(-MAX_POINTS);
  };

  return { points: pointsRef.current, addSnapshot };
}

