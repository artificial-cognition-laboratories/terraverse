<script setup lang="ts">
import type { Cube, Painted } from "./materials.ts"

/**
 * A painted material three ways: its tile alone, a wall of blocks (each painted where it stands, so a vein runs
 * on across them), and a block's three faces as a cube, lit from above. Every pixel kept square.
 */
defineProps<{ small: Painted | null; large: Painted | null; wall: Painted | null; cube: Cube | null }>()
const bg = (p: Painted | null | undefined) => (p ? { backgroundImage: `url(${p.url})` } : {})
</script>

<template>
    <div class="views">
        <div class="col">
            <div class="tile" :style="bg(small)" />
            <small>16 px, as the game draws it</small>
            <div class="tile" :style="bg(large)" />
            <small>64 px</small>
        </div>
        <div class="col grow">
            <div class="wall" :style="[bg(wall), wall ? { aspectRatio: `${wall.width} / ${wall.height}` } : {}]" />
            <small>a wall of blocks, each where it stands</small>
        </div>
        <div class="col">
            <div class="scene">
                <div class="cube">
                    <div class="face top" :style="bg(cube?.top)" />
                    <div class="face left" :style="bg(cube?.south)" />
                    <div class="face right" :style="bg(cube?.east)" />
                </div>
            </div>
            <small>a block</small>
        </div>
    </div>
</template>

<style scoped>
.views { display: flex; gap: 16px; align-items: flex-start; min-width: 0; }
.col { display: flex; flex-direction: column; gap: 6px; align-items: center; min-width: 0; }
.grow { flex: 1; }
small { color: var(--ink-faint); font-size: 0.68rem; white-space: nowrap; }
.tile, .wall, .face { image-rendering: pixelated; background-repeat: no-repeat; background-size: 100% 100%; border: 1px solid var(--glass-edge); border-radius: var(--radius); }
.tile { width: 192px; height: 192px; }
.wall { width: 100%; }
.scene { width: 220px; height: 220px; perspective: 900px; display: grid; place-items: center; }
.cube { position: relative; width: 120px; height: 120px; transform-style: preserve-3d; transform: rotateX(-30deg) rotateY(45deg); }
.face { position: absolute; inset: 0; border-radius: 0; }
.top { transform: rotateX(90deg) translateZ(60px); }
.left { transform: translateZ(60px); filter: brightness(0.78); }
.right { transform: rotateY(90deg) translateZ(60px); filter: brightness(0.6); }
</style>
