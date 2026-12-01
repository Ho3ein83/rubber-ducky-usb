import { useEffect, useRef, useState } from "react";
import { Typography } from "@mui/material";

type MouseAction = "move"
    | "left_click"
    | "left_down"
    | "left_up"
    | "right_click"
    | "right_down"
    | "right_up"
    | "mid_click"
    | "mid_down"
    | "mid_up"
    | "scroll";
type MouseMovement = { dx: number, dy: number };
type HeldButton = "left" | "right" | "middle" | null;

const TAP_MAX_MS = 250;            // touch: max duration to count as a tap
const TAP_MAX_DIST = 8;            // touch: px a finger may move and still count as a tap
const DOUBLE_TAP_MS = 300;         // window for tap-then-drag (touch) / click-then-drag (mouse)
const MOUSE_HOLD_MS = 200;         // mouse: press longer than this => down/up instead of click
const MOUSE_MOVE_THRESHOLD = 4;    // mouse: px before a press counts as a drag
const NATURAL_SCROLL = true;       // touch: fingers up => page scrolls down

type Pt = { x: number; y: number; startX: number; startY: number };

const buttonName = (button: number): HeldButton => {
    if(button === 0) return "left";
    if(button === 1) return "middle";
    if(button === 2) return "right";
    return null;
};

export default function Mouse({ onCommand }: { onCommand?: (action: MouseAction, movement: MouseMovement | null) => void }) {
    const padRef = useRef<HTMLDivElement>(null);

    // which button is currently held (drives the indicator)
    const [heldButton, setHeldButton] = useState<HeldButton>(null);

    // always call the latest callback (also from the native wheel listener and timers)
    const onCommandRef = useRef(onCommand);
    onCommandRef.current = onCommand;

    // ---- touch state ----
    const pointers = useRef(new Map<number, Pt>());
    const gesture = useRef({
                               startTime: 0,
                               maxPointers: 0,
                               moved: false,
                               pendingDrag: false, // this touch started shortly after a tap
                               dragActive: false   // left button is currently held
                           });
    const lastTapTime = useRef(0);

    // ---- mouse state ----
    const mouse = useRef({
                             pointerId: -1,
                             button: -1,
                             startX: 0,
                             startY: 0,
                             lastX: 0,
                             lastY: 0,
                             moved: false,
                             held: false,
                             dragMode: false, // press came shortly after a left click => drag and drop
                             timer: null as ReturnType<typeof setTimeout> | null
                         });
    const lastLeftClick = useRef(0);

    const log = (action: MouseAction, data?: MouseMovement) => {
        onCommandRef.current?.(action, data ?? null);
    };

    const buttonAction = (button: number, phase: "down" | "up" | "click"): MouseAction | null => {
        if(button === 0) return `left_${phase}`;
        if(button === 1) return `mid_${phase}`;
        if(button === 2) return `right_${phase}`;
        return null;
    };

    const clearMouseTimer = () => {
        const m = mouse.current;
        if(m.timer) {
            clearTimeout(m.timer);
            m.timer = null;
        }
    };

    const resetMouse = () => {
        const m = mouse.current;
        clearMouseTimer();
        m.pointerId = -1;
        m.button = -1;
        m.moved = false;
        m.held = false;
        m.dragMode = false;
        setHeldButton(null);
    };

    const pressMouse = () => {
        const m = mouse.current;
        if(m.held || m.button === -1) return;
        m.held = true;
        const action = buttonAction(m.button, "down");
        if(action) log(action);
        setHeldButton(buttonName(m.button));
    };

    const handlePointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
        e.preventDefault();
        e.currentTarget.setPointerCapture(e.pointerId);

        // ---------- Real mouse ----------
        if(e.pointerType === "mouse") {
            const m = mouse.current;
            if(m.button !== -1) return; // ignore a second button while one is active

            const now = performance.now();
            m.pointerId = e.pointerId;
            m.button = e.button;
            m.startX = m.lastX = e.clientX;
            m.startY = m.lastY = e.clientY;
            m.moved = false;
            m.held = false;
            m.dragMode = e.button === 0 && now - lastLeftClick.current < DOUBLE_TAP_MS;

            // still pressed after the delay and not moved => it's a hold
            m.timer = setTimeout(() => {
                m.timer = null;
                if(!m.moved) pressMouse();
            }, MOUSE_HOLD_MS);
            return;
        }

        // ---------- Touch / pen ----------
        const g = gesture.current;
        const map = pointers.current;

        if(map.size === 0) {
            g.startTime = performance.now();
            g.maxPointers = 0;
            g.moved = false;
            g.dragActive = false;
            g.pendingDrag = g.startTime - lastTapTime.current < DOUBLE_TAP_MS;
        }

        map.set(e.pointerId, { x: e.clientX, y: e.clientY, startX: e.clientX, startY: e.clientY });
        g.maxPointers = Math.max(g.maxPointers, map.size);
        if(map.size > 1 && !g.dragActive) g.pendingDrag = false;
    };

    const handlePointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
        // ---------- Real mouse: only while a button is pressed on the pad ----------
        if(e.pointerType === "mouse") {
            const m = mouse.current;
            if(m.button === -1 || m.pointerId !== e.pointerId) return;

            if(!m.held && !m.moved) {
                // ignore tiny jitter so a normal click doesn't nudge the cursor
                if(Math.hypot(e.clientX - m.startX, e.clientY - m.startY) <= MOUSE_MOVE_THRESHOLD) return;
                m.moved = true;
                clearMouseTimer();
                if(m.dragMode) pressMouse(); // click-then-drag => hold left button
            }

            const dx = e.clientX - m.lastX;
            const dy = e.clientY - m.lastY;
            m.lastX = e.clientX;
            m.lastY = e.clientY;
            if(dx !== 0 || dy !== 0) log("move", { dx, dy });
            return;
        }

        // ---------- Touch / pen ----------
        const g = gesture.current;
        const map = pointers.current;
        const p = map.get(e.pointerId);
        if(!p) return;

        const dx = e.clientX - p.x;
        const dy = e.clientY - p.y;
        p.x = e.clientX;
        p.y = e.clientY;

        if(Math.hypot(e.clientX - p.startX, e.clientY - p.startY) > TAP_MAX_DIST) {
            g.moved = true;
        }

        if(map.size === 1) {
            // tap-then-drag => hold left button while moving
            if(g.pendingDrag && g.moved && !g.dragActive) {
                log("left_down");
                g.dragActive = true;
                setHeldButton("left");
            }
            if(dx !== 0 || dy !== 0) log("move", { dx, dy });
        } else if(map.size === 2) {
            // each finger contributes half, so the sum equals the average movement
            const sign = NATURAL_SCROLL ? -1 : 1;
            if(dx !== 0 || dy !== 0) {
                log("scroll", { dx: (sign * dx) / 2, dy: (sign * dy) / 2 });
            }
        }
    };

    const handlePointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
        // ---------- Real mouse ----------
        if(e.pointerType === "mouse") {
            const m = mouse.current;
            if(m.button === -1 || m.pointerId !== e.pointerId || e.button !== m.button) return;

            const button = m.button;
            const wasHeld = m.held;
            const wasMoved = m.moved;
            const wasDragMode = m.dragMode;
            resetMouse();

            if(wasHeld) {
                const action = buttonAction(button, "up");
                if(action) log(action);
                if(button === 0) lastLeftClick.current = 0; // a drag doesn't start a new double-click
            } else if(!wasMoved) {
                const action = buttonAction(button, "click");
                if(action) log(action);
                if(button === 0) lastLeftClick.current = wasDragMode ? 0 : performance.now();
            }
            // pressed + moved without hold => it was only cursor movement, nothing else to send
            return;
        }

        // ---------- Touch / pen ----------
        const g = gesture.current;
        const map = pointers.current;
        if(!map.has(e.pointerId)) return;

        map.delete(e.pointerId);
        if(map.size > 0) return; // wait for the last finger

        if(g.dragActive) {
            log("left_up");
            g.dragActive = false;
            lastTapTime.current = 0;
            setHeldButton(null);
            return;
        }

        const now = performance.now();
        const isTap = !g.moved && now - g.startTime < TAP_MAX_MS;
        if(!isTap) return;

        if(g.maxPointers === 1) {
            log("left_click");
            lastTapTime.current = now;
        } else if(g.maxPointers === 2) {
            log("right_click");
        } else {
            log("mid_click");
        }
    };

    const handlePointerCancel = (e: React.PointerEvent<HTMLDivElement>) => {
        if(e.pointerType === "mouse") {
            const m = mouse.current;
            if(m.pointerId !== e.pointerId) return;
            if(m.held) {
                const action = buttonAction(m.button, "up");
                if(action) log(action); // never leave a button stuck down on the host
            }
            resetMouse();
            return;
        }

        const g = gesture.current;
        pointers.current.delete(e.pointerId);
        if(pointers.current.size === 0 && g.dragActive) {
            log("left_up");
            g.dragActive = false;
            setHeldButton(null);
        }
    };

    useEffect(() => {
        const pad = padRef.current;
        if(!pad) return;

        const handleWheel = (e: WheelEvent) => {
            e.preventDefault();
            onCommandRef.current?.("scroll", { dx: e.deltaX, dy: e.deltaY });
        };

        pad.addEventListener("wheel", handleWheel, { passive: false });
        return () => {
            pad.removeEventListener("wheel", handleWheel);
            const m = mouse.current;
            if(m.timer) clearTimeout(m.timer);
        };
    }, []);

    return (
        <div>
            <div style={{
                display: "flex",
                alignItems: "center",
                gap: "10px",
                padding: "6px 4px 12px"
            }}>
                <Typography variant="h5"
                            sx={{
                                fontSize: "15px",
                                textTransform: "uppercase",
                                opacity: "0.7"
                            }}
                >
                    Mouse
                </Typography>

                {heldButton && (
                    <Typography component="span"
                                sx={{
                                    fontSize: "12px",
                                    fontWeight: 600,
                                    textTransform: "uppercase",
                                    padding: "2px 8px",
                                    borderRadius: "999px",
                                    color: "#fff",
                                    backgroundColor: "#e53935"
                                }}
                    >
                        Held ({heldButton})
                    </Typography>
                )}
            </div>

            <div
                ref={padRef}
                className="pad"
                onPointerDown={handlePointerDown}
                onPointerMove={handlePointerMove}
                onPointerUp={handlePointerUp}
                onPointerCancel={handlePointerCancel}
                onContextMenu={(e) => e.preventDefault()}
                style={{
                    touchAction: "none",
                    userSelect: "none",
                    cursor: "crosshair",
                    outline: heldButton ? "2px solid #e53935" : "none"
                }}
            >
                Touchpad — drag to move, tap to click, two fingers to scroll / right-click
            </div>
        </div>
    );
}