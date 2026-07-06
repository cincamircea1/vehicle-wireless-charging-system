import { useEffect, useRef, useState } from 'react';
import * as signalR from '@microsoft/signalr';
import type { ParkingSnapshot } from '../types/parking';

export function useSignalR(hubUrl: string) {
  const [data, setData] = useState<ParkingSnapshot | null>(null);
  const [connected, setConnected] = useState(false);
  const connectionRef = useRef<signalR.HubConnection | null>(null);

  useEffect(() => {
    const connection = new signalR.HubConnectionBuilder()
      .withUrl(hubUrl)
      .withAutomaticReconnect()
      .build();

    connection.on('ParkingUpdate', (snapshot: ParkingSnapshot) => {
      setData(snapshot);
    });

    connection.onreconnecting(() => setConnected(false));
    connection.onreconnected(() => setConnected(true));

    connection.start()
      .then(() => setConnected(true))
      .catch(err => console.error('SignalR connection failed:', err));

    connectionRef.current = connection;

    return () => { connection.stop(); };
  }, [hubUrl]);

  return { data, connected };
}
