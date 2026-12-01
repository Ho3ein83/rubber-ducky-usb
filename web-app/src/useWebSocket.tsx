
import { useCallback, useEffect, useRef, useState } from "react";

type ConnectionStatus =
    | "connecting"
    | "connected"
    | "disconnected";

export function useWebSocket(url: string) {
    const socketRef = useRef<WebSocket | null>(null);
    const reconnectTimer = useRef<number | null>(null);
    const reconnectAttempts = useRef(0);

    const [status, setStatus] = useState<ConnectionStatus>("connecting");
    const [lastMessage, setLastMessage] = useState<unknown>(null);

    useEffect(() => {
        let stopped = false;

        const connect = () => {
            if (stopped) return;

            setStatus("connecting");

            const ws = new WebSocket(url);
            socketRef.current = ws;

            ws.onopen = () => {
                if (stopped) return;

                reconnectAttempts.current = 0;
                setStatus("connected");
                console.log("WebSocket connected");
            };

            ws.onmessage = (event) => {
                setLastMessage(event.data);
            };

            ws.onclose = () => {
                if (socketRef.current === ws) {
                    socketRef.current = null;
                }

                if (stopped) return;

                setStatus("disconnected");

                const delay = Math.min(
                    1000 * 2 ** reconnectAttempts.current,
                    30000
                );

                reconnectAttempts.current++;

                console.log(`Reconnecting in ${delay}ms...`);

                reconnectTimer.current = window.setTimeout(
                    connect,
                    delay
                );
            };

            ws.onerror = (error) => {
                console.error("WebSocket error:", error);
                ws.close();
            };
        };

        connect();

        return () => {
            stopped = true;

            if (reconnectTimer.current !== null) {
                clearTimeout(reconnectTimer.current);
            }

            socketRef.current?.close();
            socketRef.current = null;
        };
    }, [url]);

    const send = useCallback((data: unknown): boolean => {
        const ws = socketRef.current;
        console.log("Sending:", data);
        if (!ws || ws.readyState !== WebSocket.OPEN)
            return false;

        const payload = typeof data === "string"
                        ? data
                        : JSON.stringify(data);

        if (payload === undefined) return false;

        ws.send(payload);
        return true;
    }, []);

    /*function disconnect(){
        if(socketRef.current)
            socketRef.current.close();
        setDisconnected(true);
    }*/

    return {
        status,
        lastMessage,
        send
    };
}
