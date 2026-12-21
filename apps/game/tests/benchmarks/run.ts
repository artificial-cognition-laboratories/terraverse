// bun perf: the game's benchmarks (tests/benchmarks, README.md), measured and held to their budgets.
//   bun perf [name...]                        build, run every benchmark (or those whose BENCH name holds a name), compare
//   bun perf --update [name...]               the same, then tighten each budget to what was measured (never loosen)
//   bun perf --allow-regression "<why>" ...   with --update: loosen too, for a reason the commit carries
//   bun perf --no-build ...                   the binaries as they are
// A result over its budget fails the run (exit 1). Every run is kept in .output/perf/history.jsonl with its commit.
import { execFileSync, spawnSync } from "node:child_process";
import { appendFileSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";

type Result = { key: string; unit: string; ms: number; spread: number; instructions: number; cycles: number; branch_misses: number };
type Budget = { ms: number; instructions?: number; unit: string };

// What a budget allows over what it was set from: instructions barely move run to run, time moves with the machine.
const HEADROOM = { instructions: 0.03, ms: 0.25 };
// How far over a budget is over (the measure's own noise), on top of HEADROOM.
const TOLERANCE = { instructions: 0.01, ms: 0.0 };

const root = execFileSync("git", ["rev-parse", "--show-toplevel"], { cwd: import.meta.dir, encoding: "utf8" }).trim();
const budgetsFile = join(import.meta.dir, "budgets.json");

const Args = (argv: string[]) => {
	const names: string[] = [];
	let update = false;
	let build = true;
	let regression: string | null = null;
	for (let i = 0; i < argv.length; i++) {
		const a = argv[i];
		if (a === "--update") update = true;
		else if (a === "--no-build") build = false;
		else if (a === "--allow-regression") {
			regression = argv[++i] ?? "";
			if (regression.trim().length === 0) throw new Error("perf: --allow-regression needs a reason");
		} else if (a.startsWith("--")) throw new Error(`perf: no option ${a}`);
		else names.push(a);
	}
	if (regression !== null && !update) throw new Error("perf: --allow-regression goes with --update");
	return { names: names, update: update, build: build, regression: regression };
};

const Measure = (names: string[]) => {
	const out = join(root, ".output", "perf", "last.jsonl");
	mkdirSync(join(root, ".output", "perf"), { recursive: true });
	rmSync(out, { force: true });
	const filter = names.length > 0 ? [`--test-case=${names.map((n) => `*${n}*`).join(",")}`] : [];
	const env = { ...process.env, PERF_OUT: out };
	const runs: [string, string[]][] = [
		[join(root, ".output/bin/terraverse-bench"), ["--no-skip", ...filter]],
		[join(root, ".output/bin/terraverse"), ["--config", "/dev/null", "--run-game-tests", "--source-file=*tests/benchmarks/client/*", "--no-skip", ...filter]],
	];
	for (const [bin, args] of runs) {
		const run = spawnSync(bin, args, { env: env, stdio: "inherit" });
		if (run.status !== 0) throw new Error(`perf: ${bin} ${args.join(" ")} failed (${run.status ?? run.signal})`);
	}
	if (!existsSync(out)) throw new Error("perf: no benchmark ran (a name that matches none?)");
	return readFileSync(out, "utf8").split("\n").filter((l) => l.length > 0).map((l) => JSON.parse(l) as Result);
};

const Judge = (results: Result[], budgets: Record<string, Budget>) => {
	const rows = results.map((r) => {
		const b = budgets[r.key];
		if (b === undefined) return { r: r, b: b, verdict: "new" };
		const overMs = r.ms > b.ms * (1 + TOLERANCE.ms);
		const overIns = b.instructions !== undefined && r.instructions >= 0 && r.instructions > b.instructions * (1 + TOLERANCE.instructions);
		return { r: r, b: b, verdict: overMs || overIns ? `OVER (${[overIns ? "instructions" : "", overMs ? "time" : ""].filter((s) => s).join(", ")})` : "ok" };
	});
	const fmt = (n: number) => (n >= 100 ? n.toFixed(0) : n >= 1 ? n.toFixed(2) : n.toPrecision(3));
	const ins = (n: number | undefined) => (n === undefined || n < 0 ? "-" : `${(n / 1e6).toFixed(2)}M`);
	console.log("\n| benchmark | per | ms | budget | instructions | budget | spread | |\n|---|---|---:|---:|---:|---:|---:|---|");
	for (const { r, b, verdict } of rows)
		console.log(`| ${r.key} | ${r.unit} | ${fmt(r.ms)} | ${b ? fmt(b.ms) : "-"} | ${ins(r.instructions)} | ${ins(b?.instructions)} | ${(r.spread * 100).toFixed(1)}% | ${verdict} |`);
	return rows;
};

// Each budget to what was measured, plus its headroom; lowered only, unless a regression is allowed.
const Tighten = (results: Result[], budgets: Record<string, Budget>, regression: string | null) => {
	const next = { ...budgets };
	const said: string[] = [];
	for (const r of results) {
		const want: Budget = {
			ms: Number((r.ms * (1 + HEADROOM.ms)).toPrecision(3)),
			...(r.instructions >= 0 ? { instructions: Math.ceil(r.instructions * (1 + HEADROOM.instructions)) } : {}),
			unit: r.unit,
		};
		const was = budgets[r.key];
		if (was === undefined) {
			next[r.key] = want;
			said.push(`${r.key}: set`);
			continue;
		}
		const lower = (a: number | undefined, b: number | undefined) => (a === undefined ? b : b === undefined ? a : Math.min(a, b));
		next[r.key] =
			regression !== null
				? want
				: { ms: lower(was.ms, want.ms) as number, instructions: lower(was.instructions, want.instructions), unit: r.unit };
		if (JSON.stringify(next[r.key]) !== JSON.stringify(was)) said.push(`${r.key}: ${JSON.stringify(was)} → ${JSON.stringify(next[r.key])}`);
	}
	const sorted = Object.fromEntries(Object.entries(next).sort(([a], [b]) => a.localeCompare(b)));
	writeFileSync(budgetsFile, `${JSON.stringify(sorted, null, "\t")}\n`);
	return said;
};

const Keep = (results: Result[]) => {
	const rev = execFileSync("git", ["-C", root, "rev-parse", "--short", "HEAD"], { encoding: "utf8" }).trim();
	const dirty = execFileSync("git", ["-C", root, "status", "--porcelain"], { encoding: "utf8" }).trim().length > 0;
	const line = { at: new Date().toISOString(), commit: rev, dirty: dirty, results: results };
	appendFileSync(join(root, ".output", "perf", "history.jsonl"), `${JSON.stringify(line)}\n`);
};

const args = Args(process.argv.slice(2));
if (args.build) execFileSync("bash", [join(root, "apps/game/scripts/build.sh"), "-j16"], { stdio: ["ignore", "ignore", "inherit"] });
const budgets: Record<string, Budget> = existsSync(budgetsFile) ? JSON.parse(readFileSync(budgetsFile, "utf8")) : {};
const results = Measure(args.names);
Keep(results);
const rows = Judge(results, budgets);
if (args.update) {
	const said = Tighten(results, budgets, args.regression);
	console.log(said.length > 0 ? `\nbudgets.json:\n  ${said.join("\n  ")}` : "\nbudgets.json: nothing to tighten");
	if (args.regression !== null) console.log(`(a regression allowed: ${args.regression})`);
} else {
	const over = rows.filter((r) => r.verdict.startsWith("OVER"));
	const fresh = rows.filter((r) => r.verdict === "new");
	if (fresh.length > 0) console.log(`\n${fresh.length} with no budget yet: bun perf --update sets them`);
	if (over.length > 0) {
		console.log(`\nperf: ${over.length} over budget`);
		process.exit(1);
	}
}
