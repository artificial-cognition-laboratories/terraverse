<script setup lang="ts">
import { onMounted, ref, watch } from "vue"
import type { ItemFaces } from "../bridge"
import { forms } from "./forms"

/**
 * A block drawn in a form (sprint 197): the cube icon's view (its top, its front, its right side), each quarter of
 * the form a small cube textured with the block's own faces, so a slate stair looks like slate. 16 of the HUD's
 * pixels, as an icon is.
 */
const props = defineProps<{ faces: ItemFaces; form: string; label: string }>()
const canvas = ref<HTMLCanvasElement | null>(null)

const SIZE = 64 // the canvas's pixels: four a texel at the quarter's 4×4
// a place in quarters, on the canvas: +x and +z both run right (seen from the south-east), up is up
const A = Math.cos(Math.PI / 6), B = 0.5
// eight quarters tall (its top's tilt and its height), less wide: fitted to its height, centred across
const SCALE = SIZE / 8
const LEFT = (SIZE - 8 * A * SCALE) / 2
const project = (x: number, y: number, z: number): [number, number] =>
    [LEFT + (x + z) * A * SCALE, ((x - z) * B - y + 6) * SCALE]

const has = (q: bigint, x: number, y: number, z: number) =>
    x >= 0 && y >= 0 && z >= 0 && x < 4 && y < 4 && z < 4 && ((q >> BigInt(x + 4 * z + 16 * y)) & 1n) === 1n

function load(src: string): Promise<HTMLImageElement> {
    return new Promise((resolve, reject) => {
        const img = new Image()
        img.onload = () => resolve(img)
        img.onerror = () => reject(new Error(`a block's face didn't load: ${src}`))
        img.src = src
    })
}

async function draw() {
    const c = canvas.value
    const q = forms.quarters(props.form)
    if (!c || q === null) return
    const [top, side] = await Promise.all([load(props.faces.top), load(props.faces.side)])
    const ctx = c.getContext("2d")!
    ctx.setTransform(1, 0, 0, 1, 0, 0)
    ctx.clearRect(0, 0, SIZE, SIZE)
    ctx.imageSmoothingEnabled = false
    const texel = top.naturalWidth / 4 // a quarter's share of a face
    // a face: its corner, and the screen's way of its texture's u and v; `src` the quarter of the image it shows
    const face = (img: HTMLImageElement, o: [number, number, number], u: [number, number, number], v: [number, number, number], su: number, sv: number, shade: number) => {
        const [ox, oy] = project(...o)
        const [ux, uy] = project(o[0] + u[0], o[1] + u[1], o[2] + u[2])
        const [vx, vy] = project(o[0] + v[0], o[1] + v[1], o[2] + v[2])
        ctx.setTransform(ux - ox, uy - oy, vx - ox, vy - oy, ox, oy)
        ctx.drawImage(img, su * texel, sv * texel, texel, texel, 0, 0, 1.002, 1.002)
        if (shade > 0) {
            ctx.fillStyle = `rgba(0, 0, 0, ${shade})`
            ctx.fillRect(0, 0, 1.002, 1.002)
        }
    }
    // far to near: low, west and north first
    const cells: [number, number, number][] = []
    for (let y = 0; y < 4; y++) for (let z = 0; z < 4; z++) for (let x = 0; x < 4; x++) if (has(q, x, y, z)) cells.push([x, y, z])
    cells.sort((a, b) => (a[0] - a[2] + a[1]) - (b[0] - b[2] + b[1]) || a[1] - b[1])
    for (const [x, y, z] of cells) {
        // (the cube icon's own faces: the top's v runs south, the sides' down)
        if (!has(q, x, y + 1, z)) face(top, [x, y + 1, z + 1], [1, 0, 0], [0, 0, -1], x, 3 - z, 0)
        if (!has(q, x, y, z - 1)) face(side, [x, y + 1, z], [1, 0, 0], [0, -1, 0], x, 3 - y, 0.2)
        if (!has(q, x + 1, y, z)) face(side, [x + 1, y + 1, z], [0, 0, 1], [0, -1, 0], z, 3 - y, 0.4)
    }
}

onMounted(() => void draw().catch((e) => console.error(e)))
watch(() => [props.faces.top, props.faces.side, props.form], () => void draw().catch((e) => console.error(e)))
</script>

<template>
    <canvas ref="canvas" class="formed" :width="SIZE" :height="SIZE" role="img" :aria-label="label" />
</template>

<style scoped>
.formed { width: 100%; height: 100%; image-rendering: pixelated; }
</style>
