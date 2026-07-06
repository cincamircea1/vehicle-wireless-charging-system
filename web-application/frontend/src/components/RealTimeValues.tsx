import React from 'react';
import type { ParkingSnapshot } from '../types/parking';

interface Props {
  data: ParkingSnapshot;
  uptime: number;
}

const rowStyle: React.CSSProperties = {
  display: 'flex', justifyContent: 'space-between', padding: '6px 12px',
  borderBottom: '1px solid #1e293b', fontSize: 13,
};

const labelStyle: React.CSSProperties = { color: '#64748b' };
const valueStyle: React.CSSProperties = { fontWeight: 600, fontVariantNumeric: 'tabular-nums' };

function spotRow(label: string, s1: number | string, s2: number | string, unit: string, color1: string, color2: string) {
  const v1 = typeof s1 === 'number' ? s1.toFixed(2) : s1;
  const v2 = typeof s2 === 'number' ? s2.toFixed(2) : s2;
  return (
    <div style={rowStyle}>
      <span style={labelStyle}>{label}</span>
      <span>
        <span style={{ ...valueStyle, color: color1 }}>{v1}{unit}</span>
        <span style={{ color: '#334155', margin: '0 8px' }}>|</span>
        <span style={{ ...valueStyle, color: color2 }}>{v2}{unit}</span>
      </span>
    </div>
  );
}

export const RealTimeValues: React.FC<Props> = ({ data, uptime }) => {
  const power1 = data.spot1.voltage * data.spot1.current;
  const power2 = data.spot2.voltage * data.spot2.current;
  // OCV estimate: V - I×R  (R ≈ 0.09Ω for 18650)
  const ocv1 = data.spot1.voltage - data.spot1.current * 0.09;
  const ocv2 = data.spot2.voltage - data.spot2.current * 0.09;
  // Energy remaining: SoC% × capacity / 100
  const energy1 = (data.spot1.batteryPercent / 100) * 3.4; // 3.4 Ah = 3400 mAh
  const energy2 = (data.spot2.batteryPercent / 100) * 3.4;

  const uptimeMin = Math.floor(uptime / 60);
  const uptimeSec = uptime % 60;

  return (
    <div style={{
      background: 'linear-gradient(135deg, #1e293b, #334155)',
      borderRadius: 16,
      padding: 20,
      border: '2px solid #334155',
      marginBottom: 24,
    }}>
      <h3 style={{ fontSize: 14, fontWeight: 600, color: '#94a3b8', marginBottom: 12, textTransform: 'uppercase', letterSpacing: 1 }}>
        📊 Valori în Timp Real
      </h3>
      {spotRow('Tensiune', data.spot1.voltage, data.spot2.voltage, ' V', '#f59e0b', '#8b5cf6')}
      {spotRow('Tensiune în Gol (OCV)', ocv1, ocv2, ' V', '#d4a574', '#a78bfa')}
      {spotRow('Curent', data.spot1.current, data.spot2.current, ' A', '#ef4444', '#06b6d4')}
      {spotRow('Putere', power1, power2, ' W', '#f97316', '#6366f1')}
      {spotRow('Stare de Încărcare (SoC)', data.spot1.batteryPercent, data.spot2.batteryPercent, ' %', '#22c55e', '#3b82f6')}
      {spotRow('Energie Remanentă', energy1, energy2, ' Wh', '#10b981', '#2563eb')}
      <div style={rowStyle}>
        <span style={labelStyle}>Temperatură / Umiditate</span>
        <span style={{ ...valueStyle, color: '#fbbf24' }}>
          {data.temperature.toFixed(1)}°C <span style={{ color: '#334155', margin: '0 4px' }}>|</span> {data.humidity.toFixed(0)}%
        </span>
      </div>
      <div style={rowStyle}>
        <span style={labelStyle}>Stare Încărcător</span>
        <span style={{ fontWeight: 600 }}>
          <span style={{ color: data.spot1.charging === 'ENABLED' ? '#22c55e' : '#64748b' }}>S1: {data.spot1.charging.replace(/_/g, ' ')}</span>
          <span style={{ color: '#334155', margin: '0 8px' }}>|</span>
          <span style={{ color: data.spot2.charging === 'ENABLED' ? '#22c55e' : '#64748b' }}>S2: {data.spot2.charging.replace(/_/g, ' ')}</span>
        </span>
      </div>
      <div style={{ ...rowStyle, borderBottom: 'none' }}>
        <span style={labelStyle}>Timp de Funcționare</span>
        <span style={valueStyle}>{uptimeMin} min {uptimeSec} s</span>
      </div>
    </div>
  );
};
