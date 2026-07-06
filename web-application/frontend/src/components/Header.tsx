import React from 'react';
import { Car, Wifi, WifiOff } from 'lucide-react';

interface Props { carCount: number; connected: boolean; }

export const Header: React.FC<Props> = ({ carCount, connected }) => {
  return (
    <header style={{
      display: 'flex', justifyContent: 'space-between', alignItems: 'center',
      padding: '18px 0', borderBottom: '1px solid #1e293b', marginBottom: 24,
    }}>
      <div style={{ display: 'flex', alignItems: 'center', gap: 14 }}>
        <div style={{
          width: 40, height: 40, borderRadius: 10,
          background: 'linear-gradient(135deg, #f59e0b, #d97706)',
          display: 'flex', alignItems: 'center', justifyContent: 'center',
        }}>
          <Car size={22} color="white" />
        </div>
        <div>
          <h1 style={{ fontSize: 22, fontWeight: 700, letterSpacing: -0.5 }}>Smart Parking</h1>
          <p style={{ color: '#64748b', fontSize: 12, marginTop: 1 }}>Monitorizare în timp real</p>
        </div>
      </div>
      <div style={{ display: 'flex', gap: 20, alignItems: 'center' }}>
        <div style={{
          background: 'linear-gradient(135deg, #1e293b, #334155)',
          borderRadius: 12, padding: '12px 20px', border: '2px solid #334155',
          display: 'flex', alignItems: 'center', gap: 12,
        }}>
          <Car size={18} color="#94a3b8" />
          <div>
            <div style={{ fontSize: 11, color: '#64748b' }}>Mașini</div>
            <div style={{ fontSize: 26, fontWeight: 800 }}>{carCount}<span style={{ color: '#64748b', fontSize: 16 }}>/2</span></div>
          </div>
        </div>
        <div style={{ display: 'flex', alignItems: 'center', gap: 6, fontSize: 12, color: connected ? '#86efac' : '#fca5a5' }}>
          {connected ? <Wifi size={14} /> : <WifiOff size={14} />}
          {connected ? 'LIVE' : 'OFFLINE'}
        </div>
      </div>
    </header>
  );
};
