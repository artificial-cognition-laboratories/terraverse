import { createApp } from "vue"
import LabApp from "./LabApp.vue"
import { Bridge } from "../bridge/index.ts"
import { Keyboard } from "../bridge/keyboard.ts"
import { BRIDGE } from "../bridge/use.ts"
import "../theme.css"

// A lab's page (shell/lab/lab.h), in place of the game's: its own bridge, and no game store.
const bridge = Bridge()
if (!bridge.connected) throw new Error("lab.html runs inside the engine (terraverse --lab <name>)")

const app = createApp(LabApp)
app.provide(BRIDGE, bridge)
app.mount("#app")
Keyboard({ bridge: bridge })
bridge.send("ready", {})
