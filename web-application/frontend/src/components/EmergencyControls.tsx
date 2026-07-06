import React from 'react';
import { Power, PowerOff, ArrowDown, ArrowUp } from 'lucide-react';

interface Props {
  spotNum: number;
  charging: string;
  actuator: string;
}

const btnBase: React.CSSProperties = {
  display: 'flex', alignItems: 'center', gap: 6, padding: '8px 14px',
  borderRadius: 10, border: '2px solid #334155', cursor: 'pointer',
  fontSize: 12, fontWeight: 600, background: '#1e293b', color: '#e2e8f0',
  transition: 'all 0.2s',
};

async function send(url: string, body: object) {
  try {
    await fetch(url, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body),
    });
  } catch { /* backend might restart */ }
}

export const EmergencyControls: React.FC<Props> = ({ spotNum, charging, actuator }) => {
  const isCharging = charging === 'ENABLED';
  const isLowered = actuator === 'lowered';
  const isRaised = actuator === 'raised';

  return (
    <div style={{
      background: 'linear-gradient(135deg, #1e293b, #334155)',
      borderRadius: 12, padding: 14, border: '2px solid #334155', marginBottom: 10,
    }}>
      <div style={{
        fontSize: 12, fontWeight: 600, color: '#f59e0b', marginBottom: 10,
        textTransform: 'uppercase', letterSpacing: 0.5, display: 'flex', alignItems: 'center', gap: 6,
      }}>
        ⚡ Control Manual — Locul {spotNum}
      </div>

      <div style={{ display: 'flex', gap: 8, flexWrap: 'wrap' }}>
        <button
          style={{ ...btnBase, borderColor: isCharging ? '#22c55e' : '#ef4444' }}
          onClick={() => send(`/api/spot/${spotNum}/charge`, { action: isCharging ? 'stop' : 'start' })}
        >
          {isCharging ? <PowerOff size={14} /> : <Power size={14} />}
          {isCharging ? 'Oprire Încărcare' : 'Pornire Încărcare'}
        </button>

        <button
          style={{ ...btnBase, borderColor: isLowered ? '#22c55e' : '#64748b' }}
          onClick={() => send(`/api/spot/${spotNum}/actuator`, { action: 'lower' })}
          disabled={isLowered}
        >
          <ArrowDown size={14} /> Coboară Actuator
        </button>

        <button
          style={{ ...btnBase, borderColor: isRaised ? '#22c55e' : '#64748b' }}
          onClick={() => send(`/api/spot/${spotNum}/actuator`, { action: 'raise' })}
          disabled={isRaised}
        >
          <ArrowUp size={14} /> Ridică Actuator
        </button>
      </div>
    </div>
  );
};
