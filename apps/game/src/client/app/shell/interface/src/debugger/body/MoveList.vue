<script setup lang="ts">
/**
 * One category's library (families.ts): each slot a heading, its clips under it a line each. Clicking a line plays
 * it in the viewer; its dot makes it the one the game plays in that slot (for now: defaults are the store's);
 * ✕ discards it from the store. Where it came from shows on hover.
 */
import type { MotionRole, MotionVariant } from "../../bridge/index.ts"
import { families, variantOrder } from "./families.ts"

defineProps<{ roles: readonly MotionRole[]; seen: { role: string; variant: string } | null; discards: boolean }>()
const emit = defineEmits<{ see: [role: string, variant: string]; activate: [role: string, variant: string]; discard: [role: string, variant: string] }>()
const numbers = (v: MotionVariant) => (v.period !== undefined ? `${v.pace.toFixed(2)}/s` : `${(v.seconds ?? 0).toFixed(2)} s`)
const hover = (v: MotionVariant) => [v.about, v.notes].filter(Boolean).join("\n")
</script>

<template>
    <div class="moves">
        <section v-for="r in roles" :key="r.role">
            <h4>{{ families.slot(r) }} <span class="count">{{ r.variants.length }}</span></h4>
            <div v-for="v in variantOrder(r)" :key="v.id" role="button" class="line"
                :class="{ seen: seen?.role === r.role && seen.variant === v.id, active: v.id === r.chosen }" :title="hover(v)"
                @click="emit('see', r.role, v.id)">
                <button class="dot" :title="v.id === r.chosen ? 'Active in game' : 'Make it active in game'"
                    @click.stop="emit('activate', r.role, v.id)" />
                <span class="id">{{ v.id }}</span>
                <span v-if="v.id === r.default" class="tag">default</span>
                <span v-if="v.notes" class="warn" title="Scoring noticed something">!</span>
                <span class="score">{{ v.score !== undefined ? Math.round(v.score * 100) : "" }}</span>
                <span class="num">{{ numbers(v) }}</span>
                <button v-if="discards" class="discard" :disabled="v.id === r.default"
                    :title="v.id === r.default ? 'Its default: set another in assets/motion/motion.json first' : 'Discard it from the library'"
                    @click.stop="emit('discard', r.role, v.id)">✕</button>
            </div>
        </section>
    </div>
</template>

<style scoped>
.moves { padding: 2px 0 16px; }
h4 { margin: 10px 12px 2px; font-size: 10px; font-weight: 600; letter-spacing: 0.04em; text-transform: uppercase; color: var(--dt-dim); }
.count { margin-left: 4px; font-weight: 400; color: var(--dt-faint); }
.line { display: flex; align-items: center; gap: 8px; min-width: 0; height: 22px; padding: 0 6px 0 8px; color: var(--dt-dim); font-size: 11px; cursor: default; }
.line:hover { background: var(--dt-hover); color: var(--dt-ink); }
.line.active { color: var(--dt-ink); }
.line.seen { background: var(--dt-held); box-shadow: inset 2px 0 0 var(--dt-accent); }
.dot { flex: none; width: 10px; height: 10px; padding: 0; border: 1px solid var(--dt-chip-line); border-radius: 50%; background: none; cursor: default; }
.dot:hover { border-color: var(--dt-accent); }
.active .dot { border-color: var(--dt-accent); background: var(--dt-accent); }
.id { font-family: var(--mono, monospace); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; min-width: 0; }
.tag { flex: none; font-size: 10px; padding: 0 4px; border: 1px solid var(--dt-chip-line); color: var(--dt-dim); }
.warn { flex: none; font-size: 10px; color: var(--dt-warn); }
.score { margin-left: auto; flex: none; width: 22px; text-align: right; font-family: var(--mono, monospace); font-size: 10px; color: var(--dt-ink); }
.num { flex: none; width: 48px; text-align: right; font-family: var(--mono, monospace); font-size: 10px; color: var(--dt-faint); }
.discard { flex: none; width: 18px; padding: 0; border: 0; background: none; color: var(--dt-faint); font: inherit; font-size: 10px; cursor: default; visibility: hidden; }
.line:hover .discard:not(:disabled) { visibility: visible; }
.discard:hover { color: var(--dt-error); }
</style>
