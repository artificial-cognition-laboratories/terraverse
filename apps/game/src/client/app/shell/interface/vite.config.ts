import { defineConfig } from "vite"
import vue from "@vitejs/plugin-vue"
import { createReadStream, readdirSync, statSync } from "node:fs"
import { fileURLToPath } from "node:url"

const music = fileURLToPath(new URL("../../../../../assets/music/", import.meta.url))

// Relative base so the built app loads from file:// inside the engine.
export default defineConfig({
    base: "./",
    // Three pages in the engine: the game's, the debugger's beside it (shell/debugger.h), and a lab's in place of the game's (shell/lab/lab.h).
    build: {
        outDir: "../../../../../../../.output/ui/dist", emptyOutDir: true,
        rollupOptions: { input: { index: "index.html", debugger: "debugger.html", lab: "lab.html" } },
    },
    plugins: [vue(), {
        name: "local-music",
        configureServer(server) {
            // The local preview plays assets/music's tracks (src/music) without copying them into release builds.
            server.middlewares.use("/music", (request, response, next) => {
                const name = decodeURIComponent((request.url ?? "").replace(/^\//, "").split("?")[0] ?? "")
                if (!readdirSync(music).includes(name)) return next()
                const file = music + name
                const size = statSync(file).size
                const range = request.headers.range?.match(/^bytes=(\d+)-(\d*)$/)
                const start = range ? Number(range[1]) : 0
                const end = range && range[2] ? Number(range[2]) : size - 1
                if (start >= size || end < start || end >= size) {
                    response.writeHead(416, { "Content-Range": `bytes */${size}` })
                    response.end()
                    return
                }
                response.writeHead(range ? 206 : 200, {
                    "Content-Type": "audio/mpeg",
                    "Accept-Ranges": "bytes",
                    "Content-Length": end - start + 1,
                    ...(range ? { "Content-Range": `bytes ${start}-${end}/${size}` } : {}),
                })
                createReadStream(file, { start, end }).pipe(response)
            })
        },
    }],
})
