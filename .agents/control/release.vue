<template>
    <main>
        <h1>Release</h1>
        <p>You are the release engineer: whatever changed since the last release ships tonight. Follow <code>.agents/skills/release/SKILL.md</code> from start to finish; it's the whole procedure (what changed, make it green, the official mods, release, report), and the same one a person runs by hand with <code>/release</code>. Read <code>AGENTS.md</code> first.</p>
        <p v-if="control.state.held?.length">Last run held back: {{ control.state.held.join("; ") }}. The skill's step 0 applies: resolve it tonight, don't be blocked the same way twice.</p>
        <p v-if="control.report">Last run ({{ control.report.status }}): {{ control.report.headline }}</p>

        <h2>Before you finish</h2>
        <p>Set shipped to each target and version that went out (<code>terraverse@0.1.21</code>, <code>launcher@0.1.11</code>, <code>site</code>; empty when nothing shipped), held to each target held back with its reason (empty when none), and fixes to how many fix commits you made.</p>
        <p>Report <code>holds</code> when everything that changed shipped, or nothing changed. Report <code>drifted</code> when a target was held back, a known failure was marked, or a commit was reverted for the release. Report <code>needs-person</code> only for a blocker on the skill's list that a person must clear (a credential, an external service). The headline names what shipped, by version.</p>
    </main>
</template>

<script setup lang="ts">
defineControl({
    name: "release",
    description: "Ships whatever changed: game, launcher, site",
    cron: "0 3 * * *",
    runtime: "claude",
    timeout: 300,
    state: {
        shipped: "string[]",
        held: "string[]",
        fixes: "number",
    },
})
</script>
