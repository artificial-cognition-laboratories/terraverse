<script setup lang="ts">
import { PageIntro } from "../../kit/index.ts"
import GameShelf from "./GameShelf.vue"

/** The library's Games page: every game the install ships. Published games join them here once servers can be published. */
defineEmits<{ open: [name: string] }>()
</script>

<template>
    <div class="games">
        <PageIntro title="Games" note="Games made on Terraverse, each with its own rules and its own world." />
        <GameShelf title="On this install" @open="(name) => $emit('open', name)" />
    </div>
</template>
