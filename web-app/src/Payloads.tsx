import { CardActionArea, Stack, Typography } from "@mui/material";

export default function Payloads({ payloads, isLoading, onCommand }: { payloads: string[], isLoading: boolean, onCommand?: (payloadIndex: number) => void }){

    function runPayload(payloadIndex: number){
        onCommand?.(payloadIndex);
    }

    return (
        <>

            <Typography variant="h5"
                        sx={{
                            fontSize: "15px",
                            textTransform: "uppercase",
                            padding: "6px 4px 12px",
                            opacity: 0.7
                        }}
            >
                Payloads
            </Typography>

            {
                isLoading || payloads.length <= 0
                ?
                <Typography variant="body2" sx={{ opacity: 0.7, padding: "0 6px 8px" }}>
                    {
                        isLoading
                        ?
                        "Loading..."
                        :
                        "Payload list is empty"
                    }
                </Typography>
                :
                <Stack direction="column" sx={{ gap: 1 }}>
                    <Typography variant="body2" sx={{ padding: "0 6px 4px", opacity: 0.7 }}>Click on a payload to execute</Typography>
                    {
                        payloads.map((name, idx) => (
                            <CardActionArea key={name}
                                            sx={{ borderRadius: "10px" }}
                                            onClick={() => runPayload(Number(idx))}
                            >
                                <Typography variant="body2" component="div">
                                    <span>{name.replaceAll("*", "")}</span>
                                    {name.endsWith("*") && <p style={{ margin: "4px 0 0", opacity: 0.7 }}>This payload can be harmful, use with cautious!</p>}
                                </Typography>
                            </CardActionArea>
                        ))
                    }
                </Stack>
            }

        </>
    );
}