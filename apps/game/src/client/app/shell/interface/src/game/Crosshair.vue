<script setup lang="ts">
// The middle of the view: a plus, or with a gun in hand its reticle, which shows the gun's bloom (arms/bloom.h):
// four ticks standing on the edge of the cone its shots can stray in, opening as the player moves, jumps or fires
// and closing as they stop, crouch or lie down, with a faint ring on that edge and a dot where it's aimed. The
// engine says where the edge is as a share of half the view's height (hud.reticle), the same cone the server
// strays shots by. Reloading, it dims: it can't fire.
import { computed } from "vue"

const props = defineProps<{ reticle: number | null; reloading: boolean }>()

// the edge, in CSS pixels from the middle: the page fills the window, so half its height is 50vh
const gap = computed(() => props.reticle === null ? null : `max(calc(50vh * ${props.reticle}), calc(var(--u) * 3))`)
</script>

<template>
    <div v-if="gap !== null" class="reticle" :class="{ reloading }" :style="{ '--gap': gap }">
        <span class="ring" />
        <span class="tick up" />
        <span class="tick down" />
        <span class="tick left" />
        <span class="tick right" />
        <span class="dot" />
    </div>
    <div v-else class="crosshair" />
</template>

<style scoped>
/* A 9×9 plus with a dark edge: the page can't invert the world behind it. */
.crosshair {
    position: absolute;
    left: 50%;
    top: 50%;
    width: calc(var(--u) * 9);
    height: calc(var(--u) * 9);
    transform: translate(-50%, -50%);
    background:
        linear-gradient(#fff, #fff) center / var(--u) 100% no-repeat,
        linear-gradient(#fff, #fff) center / 100% var(--u) no-repeat;
    filter: drop-shadow(0 0 var(--u) rgb(0 0 0 / 0.6));
    opacity: 0.9;
}

/* The reticle: a point at the middle, everything placed from it. */
.reticle {
    --tick: calc(var(--u) * 5);
    --line: var(--u);
    /* opening is quick, as a shot kicks it; the engine eases it closed */
    --ease: 70ms cubic-bezier(0.2, 0.8, 0.3, 1);
    position: absolute;
    left: 50%;
    top: 50%;
    width: 0;
    height: 0;
    opacity: 0.95;
    transition: opacity 150ms;
}

.reticle.reloading {
    opacity: 0.35;
}

.tick,
.dot,
.ring {
    position: absolute;
    left: 0;
    top: 0;
}

/* each tick drawn from the middle outward, then pushed out to the edge: a transform, so moving it is cheap */
.tick {
    background: #fff;
    /* a crisp dark edge, so it reads on snow and on night alike */
    box-shadow: 0 0 0 1px rgb(0 0 0 / 0.55);
    transition: transform var(--ease);
}

.tick.up,
.tick.down {
    width: var(--line);
    height: var(--tick);
    margin-left: calc(var(--line) / -2);
}

.tick.left,
.tick.right {
    width: var(--tick);
    height: var(--line);
    margin-top: calc(var(--line) / -2);
}

.tick.up { transform: translateY(calc(-1 * var(--gap) - var(--tick))); }
.tick.down { transform: translateY(var(--gap)); }
.tick.left { transform: translateX(calc(-1 * var(--gap) - var(--tick))); }
.tick.right { transform: translateX(var(--gap)); }

.dot {
    width: calc(var(--u) * 2);
    height: calc(var(--u) * 2);
    margin: calc(var(--u) * -1) 0 0 calc(var(--u) * -1);
    background: #fff;
    box-shadow: 0 0 0 1px rgb(0 0 0 / 0.55);
}

/* the cone's edge itself, faint: where a shot can land */
.ring {
    width: calc(var(--gap) * 2);
    height: calc(var(--gap) * 2);
    margin: calc(-1 * var(--gap)) 0 0 calc(-1 * var(--gap));
    border: 1px solid rgb(255 255 255 / 0.22);
    border-radius: 50%;
    box-shadow: 0 0 0 1px rgb(0 0 0 / 0.12);
    transition: width var(--ease), height var(--ease), margin var(--ease);
}
</style>
