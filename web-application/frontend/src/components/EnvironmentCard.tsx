import React from 'react';
import { Thermometer, Droplets } from 'lucide-react';

interface Props { temperature: number; humidity: number; }

export const EnvironmentCard: React.FC<Props> = ({ temperature, humidity }) => {
  const tempOk = temperature > 0 && temperature < 45;
  const humOk = humidity < 85;

  return (
    <div style={{
      background: 'linear-gradient(135deg, #1e293b, #334155)',
      borderRadius: 14, padding: '16px 28px',
      display: 'flex', gap: 32, justifyContent: 'center', alignItems: 'center',
      border: '2px solid #334155',
    }}>
      <div style={{ display: 'flex', alignItems: 'center', gap: 10 }}>
        <Thermometer size={20} color={tempOk ? '#22c55e' : '#ef4444'} />
        <div>
          <div style={{ fontSize: 11, color: '#64748b' }}>Temperatură</div>
          <div style={{ fontSize: 20, fontWeight: 700, color: tempOk ? '#e2e8f0' : '#ef4444' }}>{temperature.toFixed(1)}°C</div>
        </div>
      </div>
      <div style={{ width: 1, height: 32, background: '#334155' }} />
      <div style={{ display: 'flex', alignItems: 'center', gap: 10 }}>
        <Droplets size={20} color={humOk ? '#60a5fa' : '#ef4444'} />
        <div>
          <div style={{ fontSize: 11, color: '#64748b' }}>Umiditate</div>
          <div style={{ fontSize: 20, fontWeight: 700, color: humOk ? '#e2e8f0' : '#ef4444' }}>{humidity.toFixed(0)}%</div>
        </div>
      </div>
    </div>
  );
};
