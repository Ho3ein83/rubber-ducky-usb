import { useMemo } from 'react';
import './App.css'
import { createTheme, ThemeProvider } from "@mui/material/styles";
import Home from "./Home.tsx";

function App() {

  const theme = useMemo(() => {

    return createTheme(
        {
          cssVariables: true,
          palette: {
            mode: "dark",
            primary: {
              main: "#520fa6",
              contrastText: "#fff"
            },
            secondary: {
              main: "#338dd8",
              contrastText: "#fff"
            },
            info: {
              main: "#3665ed",
              contrastText: "#fff"
            },
            success: {
              main: "#24af5d",
              contrastText: "#fff"
            },
            error: {
              main: "#ca5653",
              contrastText: "#fff"
            },
            warning: {
              main: "#d79e35",
              contrastText: "#fff"
            },
            background: {
              default: "#17151a",
              paper: "#181b21",
            },
            text: {
              primary: "#fff",
            },
          },
          typography: {
            allVariants: {
              fontFamily: "var(--font-family)"
            }
          },
          components: {
            MuiButton: {
              defaultProps: {
                disableElevation: true
              },
              styleOverrides: {
                root: {
                  borderRadius: "12px",
                  textTransform: "none"
                }
              }
            },
            MuiCard: {
              defaultProps: {
                elevation: 0
              },
              styleOverrides: {
                root: {
                  borderRadius: "18px",
                  padding: "10px"
                }
              }
            },
            MuiCardActionArea: {
              styleOverrides: {
                root: {
                  borderRadius: "18px",
                  padding: "10px"
                }
              }
            },
            MuiOutlinedInput: {
              styleOverrides: {
                root: {
                  borderRadius: "15px"
                }
              }
            },
            MuiTooltip: {
              styleOverrides: {
                tooltip: {
                  backgroundColor: "rgba(var(--text-rgb) / 0.1)",
                  color: "rgb(var(--text-rgb))",
                  padding: "6px 10px",
                  borderRadius: "8px",
                  backdropFilter: "blur(3px)",
                  "::-ms-backdrop": "blur(3px)",
                  "::-webkit-backdrop": "blur(3px)"
                }
              }
            }
          }
        }
    );

  }, []);

  return (
      <ThemeProvider theme={theme}>
        <Home />
      </ThemeProvider>
  );

}

export default App
