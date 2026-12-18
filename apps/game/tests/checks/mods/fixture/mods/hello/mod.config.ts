export default defineMod({
    title: "Hello",
    settings: {
        greeting: { type: "string", default: "Hello", description: "What players are greeted with." },
        loud: { type: "boolean", default: false },
    },
    store: {
        universe: {} as { loads: number },
    },
    schedules: {
        ping: {} as { n: number },
    },
})
