import { Button, Checkbox, Stack, Typography } from "@mui/material";
import { useEffect, useRef, useState } from "react";

export default function Keyboard({ onCommand }: { onCommand?: (commands: string[]) => void }){

    const keyboardRef = useRef<HTMLDivElement>(null);
    const holdModeRef = useRef(false);

    const [capitalize, setCapitalize] = useState(false);
    const [holdMode, setHoldMode] = useState(holdModeRef.current);
    const [held, setHeld] = useState({ ctrl: false, shift: false, alt: false, none: false });

    function getActionKey(keyCode: string){
        if(keyCode === "Control")
            return "ctrl";
        else if(keyCode === "Shift")
            return "shift";
        else if(keyCode === "Alt")
            return "alt";
        return "none";
    }

    function getActionKeys(){
        const keys = [];
        if(held.ctrl)
            keys.push("Control");
        if(held.shift)
            keys.push("Shift");
        if(held.alt)
            keys.push("Alt");
        return keys;
    }

    function sendKeys(keys: string[]){
        onCommand?.(keys);
        console.log(keys);
    }

    useEffect(() => {
        if(holdModeRef.current !== null)
            holdModeRef.current = holdMode;
        if(!holdMode)
            setHeld({ ctrl: false, shift: false, alt: false, none: false });
    }, [holdMode]);

    useEffect(() => {
        const keyboard = keyboardRef.current;

        // @ts-ignore
        function handleClick(e){
            const button = e.target.closest(".k");
            if(button){
                const key = button.getAttribute("data-code");
                if(key){
                    const action = getActionKey(key);
                    if(holdModeRef.current){
                        if(action !== "none") {
                            setHeld(prev => ({ ...prev, [action]: !prev[action] }));
                        }
                        else {
                            sendKeys([...getActionKeys(), key]);
                            setHeld({ ctrl: false, shift: false, alt: false, none: false });
                        }
                    }
                    else{
                        sendKeys([key]);
                    }
                }
            }
        }
        if(keyboard)
            keyboard.addEventListener("click", handleClick);
        return () => {
            if(keyboard)
                keyboard.removeEventListener("click", handleClick);
        }
    }, [held]);

    function charToCode(char: string){
        const charMap: Record<string, string> = {
            "`": "Backquote",
            "~": "Backquote",
            "1": "Digit1",
            "!": "Digit1",
            "2": "Digit2",
            "@": "Digit2",
            "3": "Digit3",
            "#": "Digit3",
            "4": "Digit4",
            "$": "Digit4",
            "5": "Digit5",
            "%": "Digit5",
            "6": "Digit6",
            "^": "Digit6",
            "7": "Digit7",
            "&": "Digit7",
            "8": "Digit8",
            "*": "Digit8",
            "9": "Digit9",
            "(": "Digit9",
            "0": "Digit0",
            ")": "Digit0",
            "[": "BracketLeft",
            "{": "BracketLeft",
            "]": "BracketRight",
            "}": "BracketRight",
            ";": "Semicolon",
            ":": "Semicolon",
            "'": "Quote",
            '"': "Quote",
            ",": "Comma",
            "<": "Comma",
            ".": "Period",
            "/": "Slash",
            "?": "Slash",
            "\\": "Backslash",
            "|": "Backslash",
        };
        for(let i = 97; i <= 122; i++){
            const char = String.fromCharCode(i);
            charMap[char] = `Key${char.toUpperCase()}`;
        }
        if(typeof charMap[char] === "string")
            return charMap[char];
        return "Unknown";
    }

    const shouldCapitalize = held.shift ? !capitalize : capitalize;
    const charactersRow = ["!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "_", "+"];
    const numericRow    = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "="];

    function keyWithAlt(key: string, alt: string, flexGrow: number = 1){
        return <Button variant="contained" className="k" style={{ flexGrow }} data-code={charToCode(held.shift ? alt : key)}>
            <span className="ka">{held.shift ? key : alt}</span>
            {held.shift ? alt : key}
        </Button>
    }

    return (
        <div className="kb" ref={keyboardRef}>
            <Typography variant="h5" sx={{ fontSize: "15px", textTransform: "uppercase", padding: "6px 4px 12px", opacity: "0.7" }}>Keyboard</Typography>
            <div className="kr">
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="Escape">Esc</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F1">F1</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F2">F2</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F3">F3</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F4">F4</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F5">F5</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F6">F6</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F7">F7</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F8">F8</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F9">F9</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F10">F10</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F11">F11</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="F12">F12</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="PrintScreen">PrtSc</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="Delete">Del</Button>
            </div>
            <div className="kr">
                {keyWithAlt("`", '~')}
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="Backquote">`</Button>*/}
                {
                    (held.shift ? charactersRow : numericRow).map(
                        (k, idx) => (
                            <Button key={k} variant="contained" className="k" style={{ flexGrow: 1 }} data-code={charToCode(k)}>
                                {k}
                                <span className="ka">{(held.shift ? numericRow : charactersRow)[idx]}</span>
                            </Button>
                        )
                    )
                }
                <Button variant="contained" className="k" style={{ flexGrow: 2 }} data-code="Backspace">
                    <svg width={20} height={20} viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                        <path d="M17 9L11 15M11 9L17 15M2.72 12.96L7.04 18.72C7.392 19.1893 7.568 19.424 7.79105 19.5932C7.9886 19.7432 8.21232 19.855 8.45077 19.9231C8.72 20 9.01334 20 9.6 20H17.2C18.8802 20 19.7202 20 20.362 19.673C20.9265 19.3854 21.3854 18.9265 21.673 18.362C22 17.7202 22 16.8802 22 15.2V8.8C22 7.11984 22 6.27976 21.673 5.63803C21.3854 5.07354 20.9265 4.6146 20.362 4.32698C19.7202 4 18.8802 4 17.2 4H9.6C9.01334 4 8.72 4 8.45077 4.07689C8.21232 4.14499 7.9886 4.25685 7.79105 4.40675C7.568 4.576 7.392 4.81067 7.04 5.28L2.72 11.04C2.46181 11.3843 2.33271 11.5564 2.28294 11.7454C2.23902 11.9123 2.23902 12.0877 2.28294 12.2546C2.33271 12.4436 2.46181 12.6157 2.72 12.96Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>
            </div>
            <div className="kr">
                <Button variant="contained" className="k" style={{ flexGrow: 1.5 }} data-code="Tab">Tab</Button>
                {
                    ["q", "w", "e", "r", "t", "y", "u", "i", "o", "p"].map(
                        l => <Button key={l} variant="contained" className="k" style={{ flexGrow: 1 }} data-code={charToCode(l)}>{l[shouldCapitalize ? "toUpperCase" : "toLowerCase"]()}</Button>
                    )
                }
                {keyWithAlt("[", "{")}
                {keyWithAlt("]", "}")}
                {keyWithAlt("\\", "|")}
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code={charToCode("[")}>[</Button>*/}
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code={charToCode("]")}>]</Button>*/}
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1.5 }} data-code={charToCode("\\")}>\</Button>*/}
            </div>
            <div className="kr">
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1.8 }} data-code="CapsLock">Caps</Button>*/}
                <Button variant="contained" className={"k mod" + (capitalize ? " held" : "")} style={{ flexGrow: 1.8 }} onClick={() => {
                    setCapitalize(prev => !prev);
                    sendKeys(["CapsLock"]);
                }}>
                    Caps Lock
                </Button>
                {
                    ["a", "s", "d", "f", "g", "h", "j", "k", "l"].map(
                        l => (
                            <Button key={l}
                                    variant="contained"
                                    className="k"
                                    style={{ flexGrow: 1 }}
                                    data-code={charToCode(l)}
                            >
                                {l[shouldCapitalize ? "toUpperCase" : "toLowerCase"]()}
                            </Button>
                        )
                    )
                }
                {keyWithAlt(";", ":")}
                {keyWithAlt("'", '"')}
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code={charToCode(";")}>;</Button>*/}
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code={charToCode("'")}>'</Button>*/}
                <Button variant="contained" className="k" style={{ flexGrow: 2.2 }} data-code="Enter">
                    <svg width="18" height="18" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                        <path d="M20 4V5.4C20 8.76031 20 10.4405 19.346 11.7239C18.7708 12.8529 17.8529 13.7708 16.7239 14.346C15.4405 15 13.7603 15 10.4 15H4M4 15L9 10M4 15L9 20" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>
            </div>
            <div className="kr">
                <Button variant="contained" className={"k mod" + (held.shift ? " held" : "")} style={{ flexGrow: 2.3 }} data-code="Shift">Shift</Button>
                {
                    ["z", "x", "c", "v", "b", "n", "m"].map(
                        l => (
                            <Button key={l}
                                    variant="contained"
                                    className="k"
                                    style={{ flexGrow: 1 }}
                                    data-code={charToCode(l)}
                            >
                                {l[shouldCapitalize ? "toUpperCase" : "toLowerCase"]()}
                            </Button>
                        )
                    )
                }
                {keyWithAlt(",", '<')}
                {keyWithAlt(".", '>')}
                {keyWithAlt("/", '?')}
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="Comma">,</Button>*/}
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="Period">.</Button>*/}
                {/*<Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="Slash">/</Button>*/}
                <span style={{ flexGrow: 2 }}></span>
                {/*<Button variant="contained" className={"k mod" + (shouldCapitalize ? " held" : "")} style={{ flexGrow: 2.3 }} onClick={() => setCapitalize(prev => !prev)}>
                    <svg width="18" height="18" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                        <path d="M9 13L15 13M7 17L11.2717 7.60225C11.5031 7.09323 11.6188 6.83872 11.7791 6.75976C11.9184 6.69115 12.0816 6.69115 12.2209 6.75976C12.3812 6.83872 12.4969 7.09323 12.7283 7.60225L17 17M21 3V21M3 3L3 21" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>*/}
            </div>
            <div className="kr">
                <Button variant="contained" className={"k mod" + (held.ctrl ? " held" : "")} style={{ flexGrow: 1.3 }} data-code="Control">Ctrl</Button>
                <Button variant="contained" className="k mod" style={{ flexGrow: 1.3 }} data-code="Meta">
                    <svg width="18" height="18" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                        <path d="M9 9V6C9 4.34315 7.65685 3 6 3C4.34315 3 3 4.34315 3 6C3 7.65685 4.34315 9 6 9H9ZM9 9V15M9 9H15M9 15V18C9 19.6569 7.65685 21 6 21C4.34315 21 3 19.6569 3 18C3 16.3431 4.34315 15 6 15H9ZM9 15H15M15 15H18C19.6569 15 21 16.3431 21 18C21 19.6569 19.6569 21 18 21C16.3431 21 15 19.6569 15 18V15ZM15 15V9M15 9V6C15 4.34315 16.3431 3 18 3C19.6569 3 21 4.34315 21 6C21 7.65685 19.6569 9 18 9H15Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>
                <Button variant="contained" className={"k mod" + (held.alt ? " held" : "")} style={{ flexGrow: 1.3 }} data-code="Alt">Alt</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 6 }} data-code="Space">Space</Button>
                <span style={{ flexGrow: 1 }}></span>
                <Button variant="contained" className="k" style={{ flexGrow: .7 }} data-code="ArrowUp">
                    <svg width="18" height="18" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                        <path d="M9.8 21C9.51997 21 9.37996 21 9.273 20.9455C9.17892 20.8976 9.10243 20.8211 9.0545 20.727C9 20.62 9 20.48 9 20.2V10H5L12 3L19 10H15V20.2C15 20.48 15 20.62 14.9455 20.727C14.8976 20.8211 14.8211 20.8976 14.727 20.9455C14.62 21 14.48 21 14.2 21H9.8Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>
                <span style={{ flexGrow: 1.15 }}></span>
            </div>
            <div className="kr">
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="Insert">Ins</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="Home">Home</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="End">End</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="PageUp">PgUp</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="PageDown">PgDn</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="ContextMenu">Menu</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 1 }} data-code="NumLock">NumLk</Button>
                <Button variant="contained" className="k" style={{ flexGrow: 0.6 }} data-code="ArrowLeft">
                    <svg width="18" height="18" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                        <path d="M3 12L10 5V9H20.2C20.48 9 20.62 9 20.727 9.0545C20.8211 9.10243 20.8976 9.17892 20.9455 9.273C21 9.37996 21 9.51997 21 9.8V14.2C21 14.48 21 14.62 20.9455 14.727C20.8976 14.8211 20.8211 14.8976 20.727 14.9455C20.62 15 20.48 15 20.2 15H10V19L3 12Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>
                <Button variant="contained" className="k" style={{ flexGrow: 0.6 }} data-code="ArrowDown">
                    <svg width="18" height="18" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                        <path d="M9 3.8C9 3.51997 9 3.37996 9.0545 3.273C9.10243 3.17892 9.17892 3.10243 9.273 3.0545C9.37996 3 9.51997 3 9.8 3H14.2C14.48 3 14.62 3 14.727 3.0545C14.8211 3.10243 14.8976 3.17892 14.9455 3.273C15 3.37996 15 3.51997 15 3.8V14H19L12 21L5 14H9V3.8Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>
                <Button variant="contained" className="k" style={{ flexGrow: 0.6 }} data-code="ArrowRight">
                    <svg width="18" height="18" viewBox="0 0 24 24" fill="none" xmlns="http://www.w3.org/2000/svg">
                        <path d="M21 12L14 5V9H3.8C3.51997 9 3.37996 9 3.273 9.0545C3.17892 9.10243 3.10243 9.17892 3.0545 9.273C3 9.37996 3 9.51997 3 9.8V14.2C3 14.48 3 14.62 3.0545 14.727C3.10243 14.8211 3.17892 14.8976 3.273 14.9455C3.37996 15 3.51997 15 3.8 15H14V19L21 12Z" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round"/>
                    </svg>
                </Button>
            </div>

            <Stack direction="row" sx={{ alignItems: "center" }}>
                <Checkbox value={holdMode} id="hold-mode" onChange={e => setHoldMode(e.target.checked)} />
                <Typography variant="body2" component="label" htmlFor="hold-mode" sx={{ position: "relative", bottom: "-3px", cursor: "pointer" }}>Hold-mode / hold action keys (ctrl, shift, alt, etc.)</Typography>
            </Stack>

        </div>
    );

}