import React from 'react';
import { BatteryFull, Power } from 'lucide-react';
import { ParkingSpot } from './ParkingSpot';
import type { SpotData } from '../types/parking';

interface Props {
  spotNum: number; data: SpotData;
  color: string; accentColor: string;
}

const card: React.CSSProperties = {
  background: 'linear-gradient(135deg, #1e293b, #334155)',
  borderRadius: 12, padding: 14, border: '2px solid #334155', marginBottom: 10,
};

const heading: React.CSSProperties = {
  fontSize: 12, fontWeight: 600, color: '#94a3b8',
  marginBottom: 10, textTransform: 'uppercase', letterSpacing: 0.5,
  display: 'flex', alignItems: 'center', gap: 6,
};

const row: React.CSSProperties = {
  display: 'flex', justifyContent: 'space-between', padding: '4px 0',
  borderBottom: '1px solid #1e293b', fontSize: 12,
};

export const SpotDetail: React.FC<Props> = ({ spotNum, data, color, accentColor }) => {
  const power = data.voltage * data.current;
  const chargingColor = data.charging === 'ENABLED' ? '#22c55e' : '#64748b';

  return (
    <div>
      <ParkingSpot spotNum={spotNum} data={data} />

      {/* Charging State */}
      <div style={{ ...card, textAlign: 'center' }}>
        <div style={heading}><BatteryFull size={14} color={color} /> Stare de Incarcare</div>
        <div style={{ fontSize: 48, fontWeight: 800, color, lineHeight: 1 }}>
          {data.batteryPercent}%
        </div>
        <div style={{ marginTop: 8, display: 'flex', flexDirection: 'column', gap: 2 }}>
          <div style={row}>
            <span style={{ color: '#64748b' }}>Tensiune</span>
            <span style={{ fontWeight: 600, color: '#e2e8f0' }}>{data.voltage.toFixed(2)} V</span>
          </div>
          <div style={row}>
            <span style={{ color: '#64748b' }}>Curent</span>
            <span style={{ fontWeight: 600, color: data.current >= 0 ? '#22c55e' : '#ef4444' }}>
              {data.current >= 0 ? '+' : ''}{data.current.toFixed(3)} A
            </span>
          </div>
          <div style={row}>
            <span style={{ color: '#64748b' }}>Putere</span>
            <span style={{ fontWeight: 600, color: accentColor }}>{Math.abs(power).toFixed(2)} W</span>
          </div>
          <div style={{ ...row, borderBottom: 'none' }}>
            <span style={{ color: '#64748b' }}>Incarcator</span>
            <span style={{ fontWeight: 700, color: chargingColor }}>
              {data.charging === 'ENABLED' ? 'PORNIT' : 'OPRIT'}
            </span>
          </div>
        </div>
      </div>

      {/* Actuator & Occupancy */}
      <div style={card}>
        <div style={heading}><Power size={14} color={accentColor} /> Stare Loc</div>
        <div style={row}>
          <span style={{ color: '#64748b' }}>Actuator</span>
          <span style={{ fontWeight: 600, color: '#e2e8f0' }}>{data.actuator.toUpperCase()}</span>
        </div>
        <div style={{ ...row, borderBottom: 'none' }}>
          <span style={{ color: '#64748b' }}>Loc parcare</span>
          <span style={{ fontWeight: 700, color: data.occupied ? '#22c55e' : '#64748b' }}>
            {data.occupied ? 'OCUPAT' : 'LIBER'}
          </span>
        </div>
      </div>
    </div>
  );
};
