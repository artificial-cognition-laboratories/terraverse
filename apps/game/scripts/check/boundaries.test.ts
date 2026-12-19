import { expect, test } from "bun:test"
import { compare, find, read, write } from "./boundaries"

test("an include past a part's boundary is a crossing; libraries and its own part aren't", () => {
    const f = find([
        { file: "src/engine/a.cpp", text: '#include "src/engine/b.h"\n#include "library/x/x.h"\n#include "src/server/server.h"\n#include <map>\n' },
        { file: "src/client/c.cpp", text: '#include "src/server/server.h"\n #include "src/server/platform/network/peer.h"\n' },
        { file: "src/server/s.cpp", text: '#include "tests/probe/probe.h"\n#include "src/engine/e.h"\n' },
    ])
    expect(f.crossings).toEqual([
        "src/client/c.cpp -> src/server/platform/network/peer.h",
        "src/engine/a.cpp -> src/server/server.h",
        "src/server/s.cpp -> tests/probe/probe.h",
    ])
})

test("g_settings is counted in the engine only, by word", () => {
    const f = find([
        { file: "src/engine/a.cpp", text: "g_settings->get(x); g_settings->set(y); my_g_settings_path;" },
        { file: "src/server/s.cpp", text: "g_settings->get(z);" },
    ])
    expect(f.settings).toBe(2)
})

test("the record reads back what it wrote", () => {
    const f = { crossings: ["src/engine/a.cpp -> src/server/server.h"], settings: 7 }
    expect(read(write(f))).toEqual(f)
})

test("against the record: new crossings, gone ones, and the count's move", () => {
    const kept = { crossings: ["a -> x", "b -> y"], settings: 5 }
    expect(compare(kept, { crossings: ["b -> y", "c -> z"], settings: 6 })).toEqual({ added: ["c -> z"], gone: ["a -> x"], settings: 1 })
    expect(compare(kept, kept)).toEqual({ added: [], gone: [], settings: 0 })
})
