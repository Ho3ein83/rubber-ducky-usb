import { Button, TextField, Typography } from "@mui/material";
import { useState } from "react";

export default function KeyType({ onCommand }: { onCommand?: (text: string) => void }){

    const [typeText, setTypeText] = useState("");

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
                Type
            </Typography>

            <TextField placeholder="Custom text to type"
                       variant="outlined"
                       value={typeText}
                       onChange={e => setTypeText(e.target.value)}
                       maxRows={5}
                       multiline
                       fullWidth
            />

            <Typography variant="body2"
                        sx={{ fontSize: "13px", opacity: "0.7", margin: "4px 6px 0" }}
            >Type anything here and click on "Type"</Typography>

            <Button variant="contained"
                    size="large"
                    sx={{ mt: 1, fontSize: 15 }}
                    onClick={() => {
                        if(typeText.length)
                            onCommand?.(typeText);
                    }}
            >
                Type
            </Button>
        </>
    );

}