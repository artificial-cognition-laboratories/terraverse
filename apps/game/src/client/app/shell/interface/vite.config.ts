import { defineConfig } from "vite"
import vue from "@vitejs/plugin-vue"
import { copyFileSync, createReadStream, mkdirSync, readdirSync, statSync } from "node:fs"
import { TRACKS } from "./src/music/tracks"
import { fileURLToPath } from "node:url"

const music = fileURLToPath(new URL("../../../../../assets/music/", import.meta.url))

// Relative base so the built app loads from file:// inside the engine.
export default defineConfig({
    base: "./",
    // A mod's frame is sandboxed, its origin opaque ("null"): under the dev server its modules load across
    // origins too, as the engine's shell:// serves them (host/scheme.cpp). Localhost for the page itself.
    server: { cors: { origin: [/^https?:\/\/(localhost|127\.0\.0\.1)(:\d+)?$/, "null"] } },
    // Four pages in the engine: the game's, the debugger's beside it (shell/debugger.h), a lab's in place of the game's (shell/lab/lab.h),
    // and a mod's piece in its sandboxed frame (src/view/frame.ts, sprint 187).
    build: {
        outDir: "../../../../../../../.output/ui/dist", emptyOutDir: true,
        rollupOptions: { input: { index: "index.html", debugger: "debugger.html", lab: "lab.html", frame: "frame.html" } },
    },
    plugins: [vue(), {
        // A mod's frame loads only the game's own files and what the server sent: no network, nothing inline
        // but its styles. In the build only: the dev server's own client talks to it over a socket.
        name: "frame-csp",
        apply: "build",
        transformIndexHtml: {
            order: "post",
            handler(html, context) {
                if (!context.filename.endsWith("frame.html")) return html
                const csp = "default-src 'none'; script-src shell:; style-src shell: 'unsafe-inline'; font-src shell: data:; img-src shell: data:"
                return html.replace("<head>", `<head>\n    <meta http-equiv="Content-Security-Policy" content="${csp}">`)
            },
        },
    }, {
        name: "local-music",
        configureServer(server) {
            // The local preview plays every track in assets/music (src/music) straight from the checkout.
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
        // A build ships only the tracks whose licence is recorded (assets/CREDITS.md), as dist/music.
        writeBundle(options) {
            const out = `${options.dir}/music/`
            mkdirSync(out, { recursive: true })
            for (const track of TRACKS) if (track.release) copyFileSync(music + track.file, out + track.file)
        },
    }],
})
