import { onMounted, onUnmounted, watch } from "vue"
import { useBridge } from "../bridge/use"
import { audioLevels, publishAudioLevels } from "../settings/audio"
import { useStore } from "../game/store"
import { playable, type Track } from "./tracks"

/** Seconds one track takes to hand over to the next: both play, one rising as the other falls. */
const FADE = 8
/** How often a fade's volumes are stepped: volume only, so the page never repaints for it. */
const STEP_MS = 100

/** The session's music: the tracks in order, round and round, crossfading between them; or, in a world whose
 *  game chose its own (a mod's player.ui.music: Holdout's Shredder), that one, round and round, till it says
 *  otherwise. Owned by the app's root, so it carries on from the menu into a world and back. */
export function useMusic() {
    const bridge = useBridge()
    const store = useStore()
    const playlist = Playlist({ tracks: playable(import.meta.env.DEV), gain: gain })
    let pendingGesture = false
    let gone = false

    function gain() {
        const levels = audioLevels.value
        if (!levels || levels.muted) return 0
        const focus = document.hasFocus() ? 1 : levels.background
        return Math.min(1, levels.master * levels.music * focus)
    }
    function clearGesture() {
        if (!pendingGesture) return
        pendingGesture = false
        window.removeEventListener("pointerdown", start)
        window.removeEventListener("keydown", start)
    }
    function start() {
        if (gone) return
        playlist.start().then(clearGesture).catch((error: unknown) => {
            // a page may not make sound until it's been touched: wait for the first press
            if (error instanceof DOMException && error.name === "NotAllowedError") {
                if (pendingGesture) return
                pendingGesture = true
                window.addEventListener("pointerdown", start)
                window.addEventListener("keydown", start)
            } else if (!gone) console.error("music", error)
        })
    }
    async function refresh() {
        try {
            const settings = await bridge.send("settings.get", {})
            if (!gone) publishAudioLevels(settings)
        } catch (error) { if (!gone) console.error("music: audio settings", error) }
    }

    const stopWatch = watch(audioLevels, playlist.volume)
    // (a mod's track is kept by the client beside its views, served there: client/world/views)
    const stopChosen = watch(() => store.ui.music?.file ?? null, file => playlist.choose(file ? `shell://view/${file}` : null), { immediate: true })
    onMounted(() => {
        void refresh().then(start)
        window.addEventListener("focus", refresh)
        window.addEventListener("blur", playlist.volume)
    })
    onUnmounted(() => {
        gone = true
        stopWatch()
        stopChosen()
        clearGesture()
        window.removeEventListener("focus", refresh)
        window.removeEventListener("blur", playlist.volume)
        playlist.stop()
    })
}

type Deck = { audio: HTMLAudioElement; fade: number }

/** Two decks: the one playing, and the one fading in when its track nears its end. */
function Playlist(opts: { tracks: readonly Track[]; gain: () => number }) {
    let index = 0
    let decks: Deck[] = []
    let timer: number | null = null
    let chosen: string | null = null // a game's own track, played in place of the list

    function track(): Track {
        const track = opts.tracks[index]
        if (!track) throw new Error(`music: no track ${index} of ${opts.tracks.length}`)
        return track
    }
    function newest(): Deck {
        const deck = decks[decks.length - 1]
        if (!deck) throw new Error("music: no track playing")
        return deck
    }
    function source(): string {
        return chosen ?? `/music/${track().file}`
    }
    function load(src: string): Deck {
        const audio = new Audio(src)
        audio.preload = "auto"
        audio.volume = 0
        audio.addEventListener("error", () => console.error("music: couldn't play", src, audio.error))
        return { audio: audio, fade: 0 }
    }
    function volume() {
        const gain = opts.gain()
        for (const deck of decks) deck.audio.volume = gain * deck.fade
    }
    async function start() {
        if (decks.length === 0) decks = [load(source())]
        await newest().audio.play()
        if (timer === null) timer = window.setInterval(step, STEP_MS)
    }
    /** Each step: bring the newest deck up, the older down; begin the next track when the newest nears its end. */
    function step() {
        const delta = STEP_MS / 1000 / FADE
        const rising = newest()
        rising.fade = Math.min(1, rising.fade + delta)
        for (const deck of decks.slice(0, -1)) deck.fade = Math.max(0, deck.fade - delta)
        for (const deck of decks.filter((deck) => deck !== rising && deck.fade === 0)) deck.audio.pause()
        decks = decks.filter((deck) => deck === rising || deck.fade > 0)
        const left = rising.audio.duration - rising.audio.currentTime
        if (rising.audio.ended || (Number.isFinite(left) && left <= FADE)) next()
        volume()
    }
    function next() {
        if (!chosen) index = (index + 1) % opts.tracks.length
        begin()
    }
    /** A game's own track in place of the list, or the list again (null): faded over to as a track's end is. */
    function choose(src: string | null) {
        if (src === chosen) return
        chosen = src
        if (timer !== null) begin() // (not started yet, waiting on a press: start plays it)
    }
    function begin() {
        const deck = load(source())
        decks.push(deck)
        deck.audio.play().catch((error: unknown) => console.error("music: next track", error))
    }
    function stop() {
        if (timer !== null) window.clearInterval(timer)
        timer = null
        for (const deck of decks) deck.audio.pause()
        decks = []
    }

    return { start: start, volume: volume, choose: choose, stop: stop }
}
