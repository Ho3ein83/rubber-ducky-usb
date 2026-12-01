import { Button, Card, Grid, Stack } from "@mui/material";
import Keyboard from "./Keyboard.tsx";
import { useEffect, useState } from "react";
import Mouse from "./Mouse.tsx";
import Keystroke from "./Keystroke.tsx";
import KeyType from "./KeyType.tsx";
import { useWebSocket } from "./useWebSocket.tsx";
import Payloads from "./Payloads.tsx";

type EnableItems = {
    keyboard: boolean;
    mouse: boolean;
    payload: boolean;
    payloads: boolean;
    logs: boolean;
};

export default function Home(){

    const [payloadsList, setPayloadsList] = useState<string[]>([]);
    const [isLoadingPayloads, setIsLoadingPayloads] = useState(true);

    const [enabled, /*setEnabled*/] = useState<EnableItems>({ keyboard: true, mouse: true, payload: true, payloads: true, logs: true });

    /*const toggleItem = (itemName: keyof EnableItems) => {
        setEnabled(prev => ({ ...prev, [itemName]: !prev[itemName]}));
    };*/

    // @ts-ignore
    const { status, send, disconnect } = useWebSocket(window.SOCKET_ADDR || "ws://192.168.4.1/ws");

    useEffect(() => {
        if(status === "connected"){
            // @ts-ignore
            fetch("http://" + (window.IP_ADDR || "192.168.4.1") + "/payloads").then(r => {
                r.json()
                 .then(r => setPayloadsList(r as string[]))
                 .catch(console.error)
                 .finally(() => setIsLoadingPayloads(false));
            }).catch(console.error)
        }
    }, [status]);

    return (
        <Stack direction="row" className="main-layout" sx={{ width: "100%", gap: "12px" }}>

            {/*<Card className="sidebar">

                <CardActionArea className={"bg2 ic-card" + (enabled.keyboard ? " active" : "")} onClick={() => toggleItem("keyboard")}>
                    <Stack direction="row" sx={{ alignItems: "center", gap: 1 }}>
                        <svg viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                            <path d="M7 14.5H17M6 10H6.01M10 10H10.01M14 10H14.01M18 10H18.01M5.2 18H18.8C19.9201 18 20.4802 18 20.908 17.782C21.2843 17.5903 21.5903 17.2843 21.782 16.908C22 16.4802 22 15.9201 22 14.8V9.2C22 8.0799 22 7.51984 21.782 7.09202C21.5903 6.71569 21.2843 6.40973 20.908 6.21799C20.4802 6 19.9201 6 18.8 6H5.2C4.07989 6 3.51984 6 3.09202 6.21799C2.71569 6.40973 2.40973 6.71569 2.21799 7.09202C2 7.51984 2 8.07989 2 9.2V14.8C2 15.9201 2 16.4802 2.21799 16.908C2.40973 17.2843 2.71569 17.5903 3.09202 17.782C3.51984 18 4.0799 18 5.2 18Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                        </svg>
                        <div style={{ flex: 1 }}>
                            <Typography variant="h6">Keyboard</Typography>
                            <Typography variant="body2">Send custom keystrokes</Typography>
                        </div>
                    </Stack>
                </CardActionArea>

                <CardActionArea className={"bg2 ic-card" + (enabled.mouse ? " active" : "")} onClick={() => toggleItem("mouse")}>
                    <Stack direction="row" sx={{ alignItems: "center", gap: 1 }}>
                        <svg viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                            <path d="M12 9V6M12 22C8.13401 22 5 18.866 5 15V9C5 5.13401 8.13401 2 12 2C15.866 2 19 5.13401 19 9V15C19 18.866 15.866 22 12 22Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                        </svg>
                        <div style={{ flex: 1 }}>
                            <Typography variant="h6">Mouse</Typography>
                            <Typography variant="body2">Simulate mouse movement</Typography>
                        </div>
                    </Stack>
                </CardActionArea>

                <CardActionArea className={"bg2 ic-card" + (enabled.payload ? " active" : "")} onClick={() => toggleItem("payload")}>
                    <Stack direction="row" sx={{ alignItems: "center", gap: 1 }}>
                        <svg viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                            <path d="M11 4H7.8C6.11984 4 5.27976 4 4.63803 4.32698C4.07354 4.6146 3.6146 5.07354 3.32698 5.63803C3 6.27976 3 7.11984 3 8.8V16.2C3 17.8802 3 18.7202 3.32698 19.362C3.6146 19.9265 4.07354 20.3854 4.63803 20.673C5.27976 21 6.11984 21 7.8 21H15.2C16.8802 21 17.7202 21 18.362 20.673C18.9265 20.3854 19.3854 19.9265 19.673 19.362C20 18.7202 20 17.8802 20 16.2V13M13 17H7M15 13H7M20.1213 3.87868C21.2929 5.05025 21.2929 6.94975 20.1213 8.12132C18.9497 9.29289 17.0503 9.29289 15.8787 8.12132C14.7071 6.94975 14.7071 5.05025 15.8787 3.87868C17.0503 2.70711 18.9497 2.70711 20.1213 3.87868Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                        </svg>
                        <div style={{ flex: 1 }}>
                            <Typography variant="h6">Payload</Typography>
                            <Typography variant="body2">Send a payload</Typography>
                        </div>
                    </Stack>
                </CardActionArea>

                <CardActionArea className={"bg2 ic-card" + (enabled.logs ? " active" : "")} onClick={() => toggleItem("logs")}>
                    <Stack direction="row" sx={{ alignItems: "center", gap: 1 }}>
                        <svg viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                            <path d="M4 17L10 11L4 5M12 19H20" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                        </svg>
                        <div style={{ flex: 1 }}>
                            <Typography variant="h6">Logs</Typography>
                            <Typography variant="body2">Show system logs</Typography>
                        </div>
                    </Stack>
                </CardActionArea>

            </Card>*/}

            <Grid columns={12} className="content" spacing={2} container>

                <Grid size={12}>
                    <Stack direction="row" sx={{ gap: 1, alignItems: "center" }}>
                        <Card sx={{ width: "max-content" }}>
                            <Stack direction="row" sx={{ gap: 1, alignItems: "center", justifyContent: "center" }}>
                                <span style={{ display: "block", width: "10px", height: "10px", borderRadius: "50%", background: { connecting: "var(--mui-palette-info-main)", connected: "var(--mui-palette-success-main)", disconnected: "var(--mui-palette-error-main)" }[status] }}></span>
                                <span style={{ position: "relative", bottom: "-2px", fontSize: 14, paddingInlineEnd: "5px", textTransform: "capitalize" }}>{status}</span>
                            </Stack>
                        </Card>
                        {
                            status !== "connected"
                            ?
                            <Button variant="contained"
                                    color="info"
                                    sx={{ borderRadius: "16px" }}
                                    loading={status === "connecting"}
                                    onClick={() => location.reload()}
                            >
                                Connect
                            </Button>
                            :
                            null
                        }
                    </Stack>
                </Grid>

                {
                    enabled.payloads
                    ?
                    <Grid size={{ xs: 12, lg: 12 }}>
                        <Card>
                            <Payloads payloads={payloadsList}
                                      isLoading={isLoadingPayloads}
                                      onCommand={index => send(JSON.stringify({ action: "payload", payload: index }))}
                            />
                        </Card>
                    </Grid>
                    :
                    null
                }

                {
                    enabled.keyboard
                    ?
                    <Grid size={12}>
                        <Card>
                            <Keyboard onCommand={commands => {
                                // console.log(JSON.stringify({ action: "type", commands }));
                                send(JSON.stringify({ action: "keystroke", commands: commands.join("+") }));
                            }} />
                        </Card>
                    </Grid>
                    :
                    null
                }

                {
                    enabled.keyboard
                    ?
                    <Grid size={{ xs: 12, lg: 6 }}>
                        <Card>
                            <Keystroke onCommand={(keys, isMedia) => {
                                send(JSON.stringify({ action: isMedia ? "media" : "keystroke", commands: keys.join("+") }));
                            }} />
                        </Card>
                    </Grid>
                    :
                    null
                }

                {
                    enabled.keyboard
                    ?
                    <Grid size={{ xs: 12, lg: 6 }}>
                        <Card>
                            <KeyType onCommand={text => {
                                send(JSON.stringify({ action: "type", text }));
                            }} />
                        </Card>
                    </Grid>
                    :
                    null
                }

                {
                    enabled.mouse
                    ?
                    <Grid size={{ xs: 12, lg: 6 }}>
                        <Card>
                            <Mouse onCommand={(action, movement) => {
                                send(JSON.stringify({ action: `mouse_${action}`, movement: [movement?.dx || 0, movement?.dy || 0] }));
                            }} />
                        </Card>
                    </Grid>
                    :
                    null
                }

                {
                    enabled.mouse
                    ?
                    <Grid size={{ xs: 12, lg: 6 }}>
                        {/*  Placeholder  */}
                    </Grid>
                    :
                    null
                }

            </Grid>

        </Stack>
    );
}