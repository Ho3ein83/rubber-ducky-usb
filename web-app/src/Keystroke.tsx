import { Button, Stack, TextField, Typography } from "@mui/material";

export default function Keystroke({ onCommand }: { onCommand?: (keys: string[], isMedia: boolean) => void }){

    function sendKeys(keys: string[], isMedia: boolean = false){
        onCommand?.(keys, isMedia);
    }

    return (
        <>

            <Typography variant="h5"
                        sx={{
                            fontSize: "15px",
                            textTransform: "uppercase",
                            padding: "6px 4px 12px",
                            opacity: "0.7"
                        }}
            >
                Keystroke
            </Typography>

            <TextField placeholder="Type anything"
                       variant="outlined"
                       slotProps={{
                           input: {
                               onKeyDown: e => {
                                   e.preventDefault();
                                   e.currentTarget.value = ""
                                   sendKeys([e.code]);
                               }
                           }
                       }}
                       fullWidth
            />

            <Typography variant="body2" sx={{ fontSize: "13px", opacity: "0.7", margin: "4px 6px 0" }}>Type anything here to send it to target device</Typography>

            <Stack direction="row" sx={{ gap: 1, flexWrap: "wrap" }}>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Control", "X"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Cut</span>
                    <span className="ka">Ctrl + X</span>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Control", "C"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Copy</span>
                    <span className="ka">Ctrl + C</span>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Control", "V"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Paste</span>
                    <span className="ka">Ctrl + V</span>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Control", "Z"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Undo</span>
                    <span className="ka">Ctrl + Z</span>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Control", "Y"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Redo</span>
                    <span className="ka">Ctrl + Y</span>
                </Button>

            </Stack>

            <Stack direction="row" sx={{ gap: 1, flexWrap: "wrap" }}>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Control", "A"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px", flexGrow: 0.5 }}
                >
                    <span className="kp ellipsis">Select All</span>
                    <span className="ka">Ctrl + A</span>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Alt", "F4"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px", flexGrow: 0.5 }}
                >
                    <span className="kp ellipsis">Exit</span>
                    <span className="ka">Alt + F4</span>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Alt", "Tab"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Switch Window</span>
                    <span className="ka">Alt + Tab</span>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Meta", "R"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px", flexGrow: 0.5 }}
                >
                    <span className="kp ellipsis">Run</span>
                    <span className="ka">Win + R</span>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Meta", "E"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px", flexGrow: 0.5 }}
                >
                    <span className="kp ellipsis">Files</span>
                    <span className="ka">Win + E</span>
                </Button>

            </Stack>

            <Stack direction="row" sx={{ gap: 1, flexWrap: "wrap" }}>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["Meta", "M"])}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Desktop</span>
                    <span className="ka">Win + M</span>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["VolumeUp"], true)}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Volume +</span>
                    <svg width="12" height="12" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg" className="ka">
                        <path d="M18.5 15.4999V8.49993M15 11.9999H22M9.63432 4.36561L6.46863 7.5313C6.29568 7.70425 6.2092 7.79073 6.10828 7.85257C6.01881 7.9074 5.92127 7.9478 5.81923 7.9723C5.70414 7.99993 5.58185 7.99993 5.33726 7.99993H3.6C3.03995 7.99993 2.75992 7.99993 2.54601 8.10892C2.35785 8.20479 2.20487 8.35777 2.10899 8.54594C2 8.75985 2 9.03987 2 9.59993V14.3999C2 14.96 2 15.24 2.10899 15.4539C2.20487 15.6421 2.35785 15.7951 2.54601 15.8909C2.75992 15.9999 3.03995 15.9999 3.6 15.9999H5.33726C5.58185 15.9999 5.70414 15.9999 5.81923 16.0276C5.92127 16.0521 6.01881 16.0925 6.10828 16.1473C6.2092 16.2091 6.29568 16.2956 6.46863 16.4686L9.63431 19.6342C10.0627 20.0626 10.2769 20.2768 10.4608 20.2913C10.6203 20.3038 10.7763 20.2392 10.8802 20.1175C11 19.9773 11 19.6744 11 19.0686V4.9313C11 4.32548 11 4.02257 10.8802 3.88231C10.7763 3.76061 10.6203 3.69602 10.4608 3.70858C10.2769 3.72305 10.0627 3.93724 9.63432 4.36561Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["VolumeDown"], true)}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Volume -</span>
                    <svg width="12" height="12" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg" className="ka">
                        <path d="M15 11.9999H22M9.63432 4.36561L6.46863 7.5313C6.29568 7.70425 6.2092 7.79073 6.10828 7.85257C6.01881 7.9074 5.92127 7.9478 5.81923 7.9723C5.70414 7.99993 5.58185 7.99993 5.33726 7.99993H3.6C3.03995 7.99993 2.75992 7.99993 2.54601 8.10892C2.35785 8.20479 2.20487 8.35777 2.10899 8.54594C2 8.75985 2 9.03987 2 9.59993V14.3999C2 14.96 2 15.24 2.10899 15.4539C2.20487 15.6421 2.35785 15.7951 2.54601 15.8909C2.75992 15.9999 3.03995 15.9999 3.6 15.9999H5.33726C5.58185 15.9999 5.70414 15.9999 5.81923 16.0276C5.92127 16.0521 6.01881 16.0925 6.10828 16.1473C6.2092 16.2091 6.29568 16.2956 6.46863 16.4686L9.63431 19.6342C10.0627 20.0626 10.2769 20.2768 10.4608 20.2913C10.6203 20.3038 10.7763 20.2392 10.8802 20.1175C11 19.9773 11 19.6744 11 19.0686V4.9313C11 4.32548 11 4.02257 10.8802 3.88231C10.7763 3.76061 10.6203 3.69602 10.4608 3.70858C10.2769 3.72305 10.0627 3.93724 9.63432 4.36561Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["MediaTrackPrevious"], true)}
                        sx={{ mt: 1, fontSize: 15, height: "50px" }}
                >
                    <span className="kp ellipsis">Previous</span>
                    <svg width="12" height="12" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg" className="ka">
                        <path d="M5 19V5M16.4005 6.07961L10.5617 10.7506C10.0279 11.1777 9.76097 11.3912 9.66433 11.6492C9.5796 11.8754 9.5796 12.1246 9.66433 12.3508C9.76097 12.6088 10.0279 12.8223 10.5617 13.2494L16.4005 17.9204C17.2327 18.5861 17.6487 18.919 17.9989 18.9194C18.3035 18.9197 18.5916 18.7812 18.7815 18.5432C19 18.2695 19 17.7367 19 16.671V7.329C19 6.2633 19 5.73045 18.7815 5.45677C18.5916 5.21876 18.3035 5.0803 17.9989 5.08063C17.6487 5.081 17.2327 5.41387 16.4005 6.07961Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["MediaTrackNext"], true)}
                        sx={{ mt: 1, fontSize: 15, height: "50px", flexGrow: 1.6 }}
                >
                    <span className="kp ellipsis">Play / Pause</span>
                    <svg width="12" height="12" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg" className="ka">
                        <path d="M9.5 15V9M14.5 15V9M22 12C22 17.5228 17.5228 22 12 22C6.47715 22 2 17.5228 2 12C2 6.47715 6.47715 2 12 2C17.5228 2 22 6.47715 22 12Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>

                <Button variant="contained"
                        size="large"
                        className="k"
                        onClick={() => sendKeys(["MediaTrackNext"], true)}
                        sx={{ mt: 1, fontSize: 15, height: "50px", flexGrow: 0.6 }}
                >
                    <span className="kp ellipsis">Next</span>
                    <svg width="12" height="12" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg" className="ka">
                        <path d="M19 5V19M7.59951 17.9204L13.4383 13.2494C13.9721 12.8223 14.239 12.6088 14.3357 12.3508C14.4204 12.1246 14.4204 11.8754 14.3357 11.6492C14.239 11.3912 13.9721 11.1777 13.4383 10.7506L7.59951 6.07961C6.76734 5.41387 6.35125 5.081 6.00108 5.08063C5.69654 5.0803 5.40845 5.21876 5.21846 5.45677C5 5.73045 5 6.2633 5 7.329V16.671C5 17.7367 5 18.2695 5.21846 18.5432C5.40845 18.7812 5.69654 18.9197 6.00108 18.9194C6.35125 18.919 6.76734 18.5861 7.59951 17.9204Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>

            </Stack>

        </>
    );
}