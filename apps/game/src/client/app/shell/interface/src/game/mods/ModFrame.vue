<script setup lang="ts">
/**
 * A mod's own piece (sprint 187), in a sandboxed frame of its own: its origin opaque, no network, nothing
 * of this page. Its props go in as they change; it says how big it is, what it asks for and how it failed.
 * A failure shows here as a Notice naming the piece, and goes to the log: never a blank.
 */
import { onBeforeUnmount, onMounted, ref, toRaw, watch } from "vue"
import { Notice } from "../../kit"
import type { ModPiece } from "../../bridge"
import { protocol, type Moment } from "../../view/protocol.ts"

const props = defineProps<{
    piece: ModPiece
    /** Over a film: the moment it's drawn at, said back (`painted`) once it is. */
    moment?: Moment
    /** The whole picture's its own to lay out, not only its size. */
    whole?: boolean
}>()
const emit = defineEmits<{ event: [name: string, args: unknown[]]; painted: [n: number] }>()

const frame = ref<HTMLIFrameElement | null>(null)
const size = ref<{ width: number; height: number } | null>(null)
const failed = ref<string | null>(null)
let ready = false
// a frame that never says it's ready never ran (refused its modules, its bundle never came): say so
const NEVER_MS = 8000
const never = setTimeout(() => {
    if (!ready) fail("its frame never started (see the log for why)")
}, NEVER_MS)

function fail(message: string): void {
    failed.value = message
    console.error(`${props.piece.mod}: ${props.piece.as} failed: ${message}`)
}

function post(): void {
    if (!ready || !frame.value?.contentWindow) return
    // (plain JSON: what the engine sent, and all a frame may hold)
    frame.value.contentWindow.postMessage({ type: "props", props: JSON.parse(JSON.stringify(toRaw(props.piece.props))), moment: props.moment ? { ...props.moment } : undefined }, "*")
}

function heard(e: MessageEvent): void {
    if (!frame.value || e.source !== frame.value.contentWindow) return
    const message = protocol.fromFrame(e.data)
    if (!message) return
    switch (message.type) {
        case "ready": ready = true; post(); break
        case "size": size.value = { width: message.width, height: message.height }; break
        case "event": emit("event", message.name, message.args); break
        case "painted": emit("painted", message.n); break
        case "error": fail(message.message); break
    }
}

watch(() => [props.piece.props, props.moment], post, { deep: true })
onMounted(() => window.addEventListener("message", heard))
onBeforeUnmount(() => {
    window.removeEventListener("message", heard)
    clearTimeout(never)
})
</script>

<template>
    <Notice v-if="failed" tone="danger" class="failed">{{ piece.as }} failed: {{ failed }}</Notice>
    <iframe
        v-else
        ref="frame"
        class="piece"
        sandbox="allow-scripts"
        :src="protocol.address(piece.as)"
        :title="piece.as"
        :style="whole ? { width: '100vw', height: '100vh' } : size ? { width: `${size.width}px`, height: `${size.height}px` } : { width: '0', height: '0' }"
    />
</template>

<style scoped>
.piece { display: block; border: 0; background: transparent; color-scheme: normal; }
.failed { max-width: 20rem; }
</style>
