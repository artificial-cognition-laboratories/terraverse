// bun lint:cpp: clang-format and clang-tidy over the game's C++ (AGENTS.md, Code standards).
//   bun lint:cpp --format-check [--changed [base] | paths...]   fail on any file clang-format would change
//   bun lint:cpp --format       [--changed [base] | paths...]   format them in place
//   bun lint:cpp --tidy         [--changed [base] | --all | paths...]   clang-tidy, in parallel
// Files: tracked .cpp/.cc/.h/.hpp under apps/game/{library,src,tests}, less library/vendors and *.gen.h.
// With no selection, the format modes take every file and --tidy what's changed (uncommitted, or since base).
// The style is .clang-format; the checks are .clang-tidy, strict under library/, lenient under src/.
import { existsSync, readFileSync } from "node:fs";
import { availableParallelism } from "node:os";
import { join, relative, resolve } from "node:path";
import { execFileSync, spawnSync } from "node:child_process";

const root = execFileSync("git", ["rev-parse", "--show-toplevel"], { cwd: import.meta.dir, encoding: "utf8" }).trim();
// (LINT_CPP_BUILD: another build folder holding compile_commands.json)
const build = process.env.LINT_CPP_BUILD ?? join(root, ".output/build");

const tools = Tools();
const sources = Sources({ root: root });
const args = Args({ argv: process.argv.slice(2) });
const files = sources.select({ paths: args.paths, changed: args.changed, all: args.all || (args.mode !== "tidy" && args.changed === null) });

if (files.length === 0) {
	console.log("lint:cpp: no C++ files selected");
	process.exit(0);
}
if (args.mode === "format-check") process.exit(Format({ tool: tools.need("clang-format"), root: root }).check(files));
if (args.mode === "format") process.exit(Format({ tool: tools.need("clang-format"), root: root }).apply(files));
process.exit(await Tidy({ tool: tools.need("clang-tidy"), root: root, build: build }).run(files));

// ---

function Args(opts: { argv: string[] }) {
	const modes = { "--format-check": "format-check", "--format": "format", "--tidy": "tidy" } as const;
	const [flag, ...rest] = opts.argv;
	if (flag === undefined || !(flag in modes)) usage(`give a mode: ${Object.keys(modes).join(", ")}`);
	const all = rest.includes("--all");
	const at = rest.indexOf("--changed");
	const changed = at < 0 ? null : (rest[at + 1] !== undefined && !rest[at + 1].startsWith("-") ? rest[at + 1] : "");
	const paths = rest.filter((a, i) => !a.startsWith("--") && !(at >= 0 && i === at + 1));
	if (paths.length > 0 && (changed !== null || all)) usage("give paths, or --changed, or --all: not both");
	const mode = modes[flag as keyof typeof modes];
	return { mode: mode, all: all, changed: changed, paths: paths };
}

function usage(why: string): never {
	console.error(`lint:cpp: ${why}\n  bun lint:cpp --format-check|--format|--tidy [--changed [base] | --all | paths...]`);
	process.exit(2);
}

function Tools() {
	const install = "install LLVM's tools: on Arch `pacman -S clang`, on Ubuntu `apt install clang-format clang-tidy`";
	const need = (name: string) => {
		const found = spawnSync(name, ["--version"], { encoding: "utf8" });
		if (found.error !== undefined || found.status !== 0) {
			console.error(`lint:cpp: ${name} isn't on PATH; ${install}`);
			process.exit(2);
		}
		return name;
	};
	return { need: need };
}

function Sources(opts: { root: string }) {
	const git = (...a: string[]) =>
		execFileSync("git", ["-C", opts.root, ...a], { encoding: "utf8" }).split("\n").filter((l) => l.length > 0);
	const ours = (path: string) =>
		/\.(cpp|cc|h|hpp)$/.test(path) &&
		/^apps\/game\/(library|src|tests)\//.test(path) &&
		!path.startsWith("apps/game/library/vendors/") &&
		!path.endsWith(".gen.h") &&
		existsSync(join(opts.root, path));
	const tracked = () => git("ls-files", "apps/game/library", "apps/game/src", "apps/game/tests");
	const changed = (base: string) => {
		const ranges = [...(base === "" ? [] : [[`${base}...HEAD`]]), ["HEAD"]];
		return [...ranges.flatMap((r) => git("diff", "--name-only", "--diff-filter=d", ...r)), ...git("ls-files", "--others", "--exclude-standard")];
	};
	const under = (path: string) => {
		const rel = relative(opts.root, resolve(path));
		if (!existsSync(join(opts.root, rel))) usage(`no such path: ${path}`);
		return git("ls-files", "--", rel).concat(git("ls-files", "--others", "--exclude-standard", "--", rel));
	};
	const select = (o: { paths: string[]; changed: string | null; all: boolean }) => {
		const picked = o.paths.length > 0 ? o.paths.flatMap(under) : o.all ? tracked() : changed(o.changed ?? "");
		return [...new Set(picked)].filter(ours).sort();
	};
	return { select: select };
}

function Format(opts: { tool: string; root: string }) {
	// batches, so a command line never grows past the OS's limit
	const batches = (files: string[]) => Array.from({ length: Math.ceil(files.length / 200) }, (_, i) => files.slice(i * 200, i * 200 + 200));
	const check = (files: string[]) => {
		let bad = 0;
		for (const batch of batches(files)) {
			const out = spawnSync(opts.tool, ["--dry-run", "--Werror", "--ferror-limit=3", ...batch], { cwd: opts.root, encoding: "utf8" });
			if (out.error !== undefined) throw out.error;
			const lines = out.stderr.split("\n").filter((l) => /: (error|warning): /.test(l));
			for (const l of lines) console.log(l.replace(/ \[-Wclang-format-violations\]$/, " [clang-format]"));
			bad += new Set(lines.map((l) => l.split(":")[0])).size;
			if (out.status !== 0 && lines.length === 0) {
				console.error(out.stderr);
				return 1;
			}
		}
		console.log(bad === 0 ? `lint:cpp: ${files.length} files formatted` : `lint:cpp: ${bad} of ${files.length} files need \`bun lint:cpp --format\``);
		return bad === 0 ? 0 : 1;
	};
	const apply = (files: string[]) => {
		for (const batch of batches(files)) {
			const out = spawnSync(opts.tool, ["-i", ...batch], { cwd: opts.root, encoding: "utf8", stdio: ["ignore", "inherit", "inherit"] });
			if (out.error !== undefined) throw out.error;
			if (out.status !== 0) return out.status ?? 1;
		}
		console.log(`lint:cpp: formatted ${files.length} files`);
		return 0;
	};
	return { check: check, apply: apply };
}

function Tidy(opts: { tool: string; root: string; build: string }) {
	const database = join(opts.build, "compile_commands.json");
	const entries = () => {
		if (!existsSync(database)) {
			console.error(
				`lint:cpp: no ${relative(opts.root, database)}. Configure the build with it on:\n` +
					`  cmake -S apps/game -B .output/build -DRUN_IN_PLACE=TRUE -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`,
			);
			process.exit(2);
		}
		const list = JSON.parse(readFileSync(database, "utf8")) as { file: string; directory: string }[];
		return new Map(list.map((e) => [resolve(e.directory, e.file), e.directory]));
	};
	// a header has no command of its own: it's checked through the .cpp beside it (HeaderFilterRegex)
	const units = (files: string[], known: Map<string, string>) => {
		const picked = new Set<string>();
		const missing: string[] = [];
		for (const f of files) {
			const abs = join(opts.root, f);
			const unit = /\.(h|hpp)$/.test(f) ? abs.replace(/\.(h|hpp)$/, ".cpp") : abs;
			if (known.has(unit)) picked.add(unit);
			else missing.push(f);
		}
		return { picked: [...picked], missing: missing };
	};
	// clang-tidy names a file as its command did (often relative to the build's folder): name it from the repo root
	const located = (line: string, directory: string) =>
		line.replace(/^([^:]+)(?=:\d+:\d+: )/, (path) => relative(opts.root, resolve(directory, path)));
	const one = async (file: string, directory: string) => {
		const proc = Bun.spawn([opts.tool, "-p", opts.build, "--quiet", file], { cwd: opts.root, stdout: "pipe", stderr: "pipe" });
		const [out, err, code] = await Promise.all([new Response(proc.stdout).text(), new Response(proc.stderr).text(), proc.exited]);
		const diagnostics = out.split("\n").filter((l) => /: (warning|error): /.test(l)).map((l) => located(l, directory));
		const failed = code !== 0 && diagnostics.length === 0 ? [`${relative(opts.root, file)}: clang-tidy exited ${code}: ${err.trim().split("\n").at(-1)}`] : [];
		return { diagnostics: [...diagnostics, ...failed], code: code };
	};
	const run = async (files: string[]) => {
		const known = entries();
		const { picked, missing } = units(files, known);
		for (const f of missing) console.log(`lint:cpp: skipped ${f}: not in compile_commands.json (not built in this configuration, or a header with no .cpp beside it)`);
		const queue = [...picked];
		const seen = new Set<string>();
		let worst = 0;
		const worker = async () => {
			for (let file = queue.shift(); file !== undefined; file = queue.shift()) {
				const result = await one(file, known.get(file) ?? opts.root);
				for (const d of result.diagnostics) if (!seen.has(d)) (seen.add(d), console.log(d));
				worst = Math.max(worst, result.code);
			}
		};
		await Promise.all(Array.from({ length: Math.min(availableParallelism(), picked.length) }, worker));
		const errors = [...seen].filter((d) => /: error: /.test(d)).length;
		console.log(`lint:cpp: tidied ${picked.length} files: ${seen.size - errors} warnings, ${errors} errors`);
		return worst === 0 ? 0 : 1;
	};
	return { run: run };
}
