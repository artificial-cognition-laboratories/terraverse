import type { ItemTool } from "../bridge"

/** Each grade of rock, soft to past rock itself, by one everyone knows (the engine's gear::rockGrade, 1–4). */
const ROCK = ["soft rock, as chalk", "firm rock, as limestone", "hard rock, as granite", "any rock"] as const
const WHOLE = 65536 // a stack's wear, worn right through

/** What a tool's for and how long it has left, a line each: "Bites hard rock, as granite", "About 320 of 500 uses left". */
export function describeTool(tool: ItemTool, wear: number): string[] {
    const left = Math.max(1, Math.round(tool.uses * (1 - wear / WHOLE)))
    const rock = tool.bites === null ? undefined : ROCK[tool.bites - 1]
    return [
        ...(rock ? [`Bites ${rock}`] : []),
        wear > 0 ? `About ${left} of ${tool.uses} uses left` : `${tool.uses} uses`,
    ]
}
