import React from 'react';
import { Header } from './components/Header';
import { SpotDetail } from './components/SpotDetail';
import { Thermometer, Droplets } from 'lucide-react';
import { useSignalR } from './hooks/useSignalR';

const App: React.FC = () => {
  const { data, connected } = useSignalR('/hubs/parking');

  if (!data) {
    return (
      <div style={{ display: 'flex', justifyContent: 'center', alignItems: 'center', height: '100vh', color: '#64748b' }}>
        <div style={{ textAlign: 'center' }}>
          <h1 style={{ fontSize: 22, marginBottom: 8 }}>Smart Parking — Monitorizare Baterie</h1>
          <p style={{ fontSize: 14 }}>Se conecteaza la server{connected ? '...' : ' — porneste backend-ul .NET si ESP32-ul'}</p>
        </div>
      </div>
    );
  }

  return (
    <div style={{ maxWidth: 1200, margin: '0 auto', padding: '0 28px 48px' }}>
      <Header carCount={data.carCount} connected={connected} />

      {/* Environment Card */}
      <div style={{
        background: 'linear-gradient(135deg, #1e293b, #334155)',
        borderRadius: 12, padding: '10px 18px',
        border: '2px solid #334155', marginBottom: 14,
        display: 'flex', justifyContent: 'center', gap: 32,
        fontSize: 13, color: '#e2e8f0',
      }}>
        <span style={{ display: 'flex', alignItems: 'center', gap: 6 }}>
          <Thermometer size={16} color="#f59e0b" /> {data.temperature.toFixed(1)}°C
        </span>
        <span style={{ display: 'flex', alignItems: 'center', gap: 6 }}>
          <Droplets size={16} color="#3b82f6" /> {data.humidity.toFixed(0)}%
        </span>
      </div>

      <div style={{ display: 'flex', gap: 14 }}>
        <div style={{ flex: 1, minWidth: 0 }}>
          <SpotDetail spotNum={1} data={data.spot1} color="#f59e0b" accentColor="#d97706" />
        </div>
        <div style={{ flex: 1, minWidth: 0 }}>
          <SpotDetail spotNum={2} data={data.spot2} color="#3b82f6" accentColor="#2563eb" />
        </div>
      </div>

      <footer style={{ textAlign: 'center', marginTop: 20, color: '#475569', fontSize: 11 }}>
        Smart Parking BMS Dashboard &nbsp;|&nbsp; {new Date(data.timestamp).toLocaleTimeString('ro-RO')}
      </footer>
    </div>
  );
};

export default App;
