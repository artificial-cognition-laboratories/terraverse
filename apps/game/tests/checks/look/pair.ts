// The near world against the far view, at one spot (sprint 168): the look (index.ts) taken twice, the same views and
// times, once with the near world out to NEAR nodes and once to FAR (a few: the far view drawn from the eye's feet),
// so the same land and trees are drawn by each. A sheet of them side by side, and for each view a grid of regions,
// each's mean colour, saturation and contrast (its luma's spread: what shading and texture there is) near and far,
// so a change to the far view's judged by what it closes, not by eye alone.
//   [NEAR=90] [FAR=16] [GRID=4x3] (and any of the look's: WORLD, TIMES, VIEWS, OVER, CONF, SETTLE, ...) bun shots:pair [label]
// The pictures: .output/look/<label>-near/ and -far/; the sheet and the table: .output/look/<label>.png, .md
import { readdirSync, writeFileSync } from "node:fs"
import { join } from "node:path"

const root = (await Bun.$`git rev-parse --show-toplevel`.text()).trim()
const env = process.env
const label = process.argv[2] ?? "pair"
const near = Number(env.NEAR ?? 90), far = Number(env.FAR ?? 16)
const [cols, rows] = (env.GRID ?? "4x3").split("x").map(Number)
const look = join(root, ".output/look")

for (const [side, range] of [["near", near], ["far", far]] as const) {
    console.log(`== ${side}: the near world out to ${range} nodes`)
    const conf = [env.CONF ?? "", `viewing_range = ${range}`].filter(c => c.trim()).join("; ")
    const run = Bun.spawnSync(["bun", join(root, "apps/game/tests/checks/look/index.ts"), `${label}-${side}`], {
        env: { ...env, CONF: conf, BASE: "-" }, stdout: "inherit", stderr: "inherit",
    })
    if (run.exitCode !== 0)
        throw new Error(`the look's ${side} run failed (exit ${run.exitCode})`)
}

const shots = readdirSync(join(look, `${label}-near`)).filter(f => /^\d+-\d+\.png$/.test(f)).sort()
const lines = [`# ${label}: near (${near} nodes) | far (${far})`, "",
    "Each view's regions (columns left to right, rows top to bottom, the HUD's bottom fifth left out): mean colour,",
    "saturation and luma spread (0..255), near → far.", ""]
const pairs: string[] = []
for (const shot of shots) {
    const a = join(look, `${label}-near`, shot), b = join(look, `${label}-far`, shot)
    const pair = join(look, `${label}-${shot}`)
    await Bun.$`magick ${a} ${b} +append ${pair}`.quiet()
    pairs.push(pair)
    lines.push(`## ${shot}`, "", "| region | colour | saturation | spread |", "|---|---|---|---|")
    const [w, h] = (await Bun.$`magick identify -format "%w %h" ${a}`.text()).split(" ").map(Number)
    const rw = Math.floor(w / cols), rh = Math.floor(h * 0.8 / rows)
    for (let r = 0; r < rows; r++)
        for (let c = 0; c < cols; c++) {
            const [na, fa] = [await stats(a, c * rw, r * rh, rw, rh), await stats(b, c * rw, r * rh, rw, rh)]
            lines.push(`| ${c},${r} | ${hex(na.rgb)} → ${hex(fa.rgb)} | ${na.sat} → ${fa.sat} | ${na.spread} → ${fa.spread} |`)
        }
    lines.push("")
}
await Bun.$`magick ${pairs} -resize 50% -append ${join(look, `${label}.png`)}`.quiet()
for (const p of pairs) await Bun.$`rm ${p}`.quiet()
writeFileSync(join(look, `${label}.md`), lines.join("\n"))
console.log(lines.join("\n"))
console.log(`sheet: ${join(look, `${label}.png`)}`)

// a region's mean colour (0..255 each), its mean saturation and its luma's standard deviation (0..255)
async function stats(file: string, x: number, y: number, w: number, h: number) {
    const crop = `${w}x${h}+${x}+${y}`
    const rgb = await Bun.$`magick ${file} -crop ${crop} +repage -format "%[fx:mean.r*255] %[fx:mean.g*255] %[fx:mean.b*255]" info:`.text()
    const sat = await Bun.$`magick ${file} -crop ${crop} +repage -colorspace HSL -channel G -separate -format "%[fx:mean*255]" info:`.text()
    const spread = await Bun.$`magick ${file} -crop ${crop} +repage -colorspace Gray -format "%[fx:standard_deviation*255]" info:`.text()
    return { rgb: rgb.trim().split(" ").map(v => Math.round(Number(v))), sat: Math.round(Number(sat)), spread: Math.round(Number(spread)) }
}

function hex(rgb: number[]) {
    return "#" + rgb.map(v => v.toString(16).padStart(2, "0")).join("")
}
