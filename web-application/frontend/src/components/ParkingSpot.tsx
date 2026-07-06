import React from 'react';
import { Zap, Plug, MoveDown, MoveUp, ArrowDown, ArrowUp } from 'lucide-react';
import type { SpotData } from '../types/parking';

interface Props { spotNum: number; data: SpotData; }

const statusColors: Record<string, string> = {
  ENABLED: '#22c55e', DISABLED: '#64748b', STOPPED_FULL: '#3b82f6',
  STOPPED_NO_CAR: '#f59e0b', STOPPED_UNSAFE_TEMP: '#ef4444', STOPPED_SENSOR_ERR: '#ef4444',
};

export const ParkingSpot: React.FC<Props> = ({ spotNum, data }) => {
  const color = statusColors[data.charging] ?? '#64748b';
  const actIcon = data.actuator === 'lowered' ? MoveDown : data.actuator === 'raised' ? MoveUp
    : data.actuator === 'lowering' ? ArrowDown : data.actuator === 'raising' ? ArrowUp : MoveUp;

  return (
    <div style={{
      background: 'linear-gradient(135deg, #1e293b, #334155)',
      borderRadius: 14, padding: 20, border: `2px solid ${data.occupied ? color : '#334155'}`,
      boxShadow: data.occupied ? `0 0 16px ${color}22` : 'none', transition: 'all 0.3s',
      marginBottom: 12,
    }}>
      <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', marginBottom: 12 }}>
        <div style={{ display: 'flex', alignItems: 'center', gap: 8 }}>
          <div style={{
            width: 32, height: 32, borderRadius: 8,
            background: data.occupied ? `${color}33` : '#334155',
            display: 'flex', alignItems: 'center', justifyContent: 'center',
          }}>
            <span style={{ fontSize: 14, fontWeight: 700, color }}>{spotNum}</span>
          </div>
          <h3 style={{ fontSize: 15, fontWeight: 600 }}>Locul {spotNum}</h3>
        </div>
        <span style={{
          padding: '3px 10px', borderRadius: 12, fontSize: 11, fontWeight: 600,
          background: data.occupied ? '#22c55e22' : '#64748b22',
          color: data.occupied ? '#86efac' : '#94a3b8',
        }}>
          {data.occupied ? 'OCUPAT' : 'LIBER'}
        </span>
      </div>

      <div style={{ display: 'flex', alignItems: 'center', gap: 6, marginBottom: 10, color: '#94a3b8', fontSize: 12 }}>
        {React.createElement(actIcon, { size: 14 })} {data.actuator}
      </div>

      <div style={{ marginBottom: 12 }}>
        <div style={{ display: 'flex', justifyContent: 'space-between', marginBottom: 3, fontSize: 12 }}>
          <span style={{ color: '#64748b' }}>Baterie</span>
          <span style={{ fontWeight: 700, color }}>{data.batteryPercent}%</span>
        </div>
        <div style={{ height: 6, background: '#0f172a', borderRadius: 3, overflow: 'hidden' }}>
          <div style={{ height: '100%', width: `${data.batteryPercent}%`, background: `linear-gradient(90deg, ${color}, ${color}cc)`, borderRadius: 3, transition: 'width 0.5s' }} />
        </div>
      </div>

      <div style={{ display: 'grid', gridTemplateColumns: '1fr 1fr', gap: 8, marginBottom: 10 }}>
        <div style={{ background: '#0f172a', borderRadius: 8, padding: 10, textAlign: 'center' }}>
          <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'center', gap: 4, marginBottom: 2 }}>
            <Zap size={12} color="#f59e0b" /><span style={{ fontSize: 11, color: '#64748b' }}>Tensiune</span>
          </div>
          <div style={{ fontSize: 15, fontWeight: 600 }}>{data.voltage.toFixed(2)} V</div>
        </div>
        <div style={{ background: '#0f172a', borderRadius: 8, padding: 10, textAlign: 'center' }}>
          <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'center', gap: 4, marginBottom: 2 }}>
            <Plug size={12} color="#ef4444" /><span style={{ fontSize: 11, color: '#64748b' }}>Curent</span>
          </div>
          <div style={{ fontSize: 15, fontWeight: 600 }}>{data.current.toFixed(3)} A</div>
        </div>
      </div>

      <div style={{ textAlign: 'center', padding: '6px 14px', borderRadius: 8, background: `${color}22`, color, fontWeight: 700, fontSize: 12, letterSpacing: 0.5 }}>
        {data.charging.replace(/_/g, ' ')}
      </div>
    </div>
  );
};
