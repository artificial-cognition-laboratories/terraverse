<script setup lang="ts">
// The middle of the view: a plus, or with a gun in hand a gun's reticle (sprint 191): four ticks round an open
// middle and a dot, so what's aimed at stays in sight.
defineProps<{ gun: boolean }>()
</script>

<template>
    <div v-if="gun" class="reticle">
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

.reticle {
    position: absolute;
    left: 50%;
    top: 50%;
    width: calc(var(--u) * 21);
    height: calc(var(--u) * 21);
    transform: translate(-50%, -50%);
    filter: drop-shadow(0 0 var(--u) rgb(0 0 0 / 0.7));
    opacity: 0.9;
}

.tick,
.dot {
    position: absolute;
    background: #fff;
}

.tick.up,
.tick.down {
    left: calc(50% - var(--u) / 2);
    width: var(--u);
    height: calc(var(--u) * 6);
}

.tick.up { top: 0; }
.tick.down { bottom: 0; }

.tick.left,
.tick.right {
    top: calc(50% - var(--u) / 2);
    width: calc(var(--u) * 6);
    height: var(--u);
}

.tick.left { left: 0; }
.tick.right { right: 0; }

.dot {
    left: calc(50% - var(--u));
    top: calc(50% - var(--u));
    width: calc(var(--u) * 2);
    height: calc(var(--u) * 2);
}
</style>
