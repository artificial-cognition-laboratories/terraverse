// The HUD's small pictures (sprint 195), as rows of letters for Pixels.vue: each a colour of its palette.

/** A flask, its liquid from the bottom: rows marked L are liquid when that high, the rest glass. */
export const FLASK = [
    "...KKKK...",
    "...KCCK...",
    "...KCCK...",
    "..KGGGGK..",
    ".KGGGGGGK.",
    "KGGGGGGGGK",
    "KGGGGGGGGK",
    "KGGGGGGGGK",
    "KGGGGGGGGK",
    "KGGGGGGGGK",
    "KGGGGGGGGK",
    "KGGGGGGGGK",
    ".KGGGGGGK.",
    "..KKKKKK..",
]

export const COIN = {
    rows: [
        "..KKKK..",
        ".KYYYHK.",
        "KYYHHYYK",
        "KYHYYDYK",
        "KYHYYDYK",
        "KYYDDYYK",
        ".KYYYDK.",
        "..KKKK..",
    ],
    palette: { K: "#3a2a0c", Y: "#d9a92e", H: "#fff0a8", D: "#9a6e16" },
}

export const GLYPHS = {
    cold: {
        rows: [
            "...W...",
            ".W.W.W.",
            "..WWW..",
            "WWWBWWW",
            "..WWW..",
            ".W.W.W.",
            "...W...",
        ],
        palette: { W: "#bfe6ff", B: "#ffffff" },
    },
    fire: {
        rows: [
            "...R...",
            "..RR...",
            "..ROR..",
            ".ROOR.R",
            ".ROYOR.",
            "ROYYYOR",
            ".ROYOR.",
        ],
        palette: { R: "#c2321c", O: "#f07a22", Y: "#ffd860" },
    },
    storm: {
        rows: [
            "....YY.",
            "...YY..",
            "..YY...",
            ".YYYYY.",
            "...YY..",
            "..YY...",
            ".YY....",
        ],
        palette: { Y: "#d8c8ff" },
    },
    lock: {
        rows: [
            "..GGG..",
            ".G...G.",
            ".G...G.",
            "GGGGGGG",
            "GGG.GGG",
            "GGG.GGG",
            "GGGGGGG",
        ],
        palette: { G: "#5b6270" },
    },
} as const
