import React from 'react';
import {
  LineChart, Line, XAxis, YAxis, CartesianGrid, Tooltip, Legend, ResponsiveContainer,
} from 'recharts';
import type { DataPoint } from '../hooks/useHistory';

interface Props { points: DataPoint[]; }

const section: React.CSSProperties = {
  background: 'linear-gradient(135deg, #1e293b, #334155)',
  borderRadius: 16,
  padding: 20,
  border: '2px solid #334155',
};

const titleStyle: React.CSSProperties = {
  fontSize: 14, fontWeight: 600, color: '#94a3b8',
  marginBottom: 12, textTransform: 'uppercase', letterSpacing: 1,
};

export const Charts: React.FC<Props> = ({ points }) => {
  if (points.length < 2) return null;

  return (
    <div style={section}>
      <div style={titleStyle}>🌡️ Mediu Ambiant</div>
      <ResponsiveContainer width="100%" height={180}>
        <LineChart data={points}>
          <CartesianGrid strokeDasharray="3 3" stroke="#334155" />
          <XAxis dataKey="time" tick={{ fill: '#64748b', fontSize: 10 }} interval="preserveStartEnd" />
          <YAxis yAxisId="left"  domain={['dataMin - 2', 'dataMax + 2']} tick={{ fill: '#64748b', fontSize: 10 }} />
          <YAxis yAxisId="right" orientation="right" domain={[0, 100]} tick={{ fill: '#64748b', fontSize: 10 }} />
          <Tooltip contentStyle={{ background: '#0f172a', border: '1px solid #334155', borderRadius: 8, color: '#e2e8f0' }} />
          <Legend wrapperStyle={{ fontSize: 12 }} />
          <Line yAxisId="left"  type="monotone" dataKey="temperature" stroke="#fbbf24" strokeWidth={2} dot={false} name="Temperatura (°C)" />
          <Line yAxisId="right" type="monotone" dataKey="humidity"    stroke="#60a5fa" strokeWidth={2} dot={false} name="Umiditate (%)" />
        </LineChart>
      </ResponsiveContainer>
    </div>
  );
};
