// mod.config.ts and server.config.ts: read without running any mod.
export {}

declare global {
    /** What a server can choose about a mod, set once per server and held for every world on it. */
    type SettingDeclaration =
        | { type: "number"; default: number; range?: readonly [number, number]; step?: number; unit?: string; description?: string }
        | { type: "boolean"; default: boolean; description?: string }
        | { type: "choice"; default: string; options: Record<string, string>; description?: string }
        | { type: "string"; default: string; pattern?: string; description?: string }

    interface ModConfig {
        /** How players see the mod. Its id is in package.json. */
        title?: string
        /** What a server may choose: `mod.settings` in the mod, checked before it runs. */
        settings?: Record<string, SettingDeclaration>
        /**
         * What it keeps (`mod.store`, `world.store`): each a shape, written `{} as { fired: number }`, so
         * the store's keys and values are typed. Kept as plain data, saved as it's written.
         */
        store?: { universe?: object; world?: object }
        /** What it can schedule for later, kept across restarts (`game.time.schedule`): each name's data, `{} as { pos: Vec3 }`. */
        schedules?: Record<string, object>
        /** What it's for on the registry: one to three, from a fixed list, so Browse's filters mean one thing. Needed to publish. */
        categories?: readonly ModCategory[]
    }
    /** The registry's categories (ArcLabs: platform/terrafirma/categories.ts holds the same list). */
    type ModCategory = "games" | "survival" | "building" | "machines" | "matter" | "world" | "textures" | "library"
    function defineMod<C extends ModConfig>(config: C): C

    interface ServerConfig {
        /** How players see the server. Its id is in package.json. */
        title?: string
        /**
         * The star system, as a world code: "TF9.dGVycmE". Fixed once the universe is made:
         * changing it would be a different universe.
         */
        system: string
        /**
         * A bounded piece of flat land instead of the system's planets: one up, bedrock under
         * it, nothing past its edge. A disc is round from above, a cube square and as deep as
         * it's across. Its land is the system's planet's, cut out at `at` and laid flat
         * ("terrain", the default), or rolling noise of its land settings ("noise"). Left out,
         * the world is the system. Fixed once the universe is made, as `system` is.
         */
        world?: {
            shape: "disc" | "cube"
            /** Blocks across. */
            size: 128 | 256 | 512 | 1024 | 2048 | 4096 | 8192 | 16384
            land?: "terrain" | "noise"
            /**
             * How its land stands: the planet's own ("planet", the default), or one level all round
             * ("flat"), its soil and plants still the planet's. Flat needs the planet's land ("terrain").
             */
            relief?: "planet" | "flat"
            /** Where on the planet the land is cut from: [latitude, longitude] in degrees. */
            at?: [number, number]
        }
        /**
         * The worlds players can be on, by name: each a body of the system ("@home" for
         * the one the system is generated around). Not used yet: every body is there.
         */
        worlds?: Record<string, string>
        /**
         * How the game is played, for every world on this server however it's started. Left out,
         * a world keeps its own (survival worlds made from the menu choose these).
         */
        rules?: {
            /** Players take damage and can die. */
            damage?: boolean
            /** Everyone builds freely, flies and takes from the whole catalogue. */
            creative?: boolean
            /** The sky held at this hour (0–24, local: where the sun sets at 18, 17 is a long evening), its days not turning. Timers still run. */
            hour?: number
        }
        /** Each mod's settings, by package name: typed from what the mods declare, checked before they run. */
        settings?: ServerSettings
        access?: {
            /** Who may join. Not enforced yet. */
            join?: "anyone" | "friends" | "invited"
            /** Accounts by role. Not used yet. */
            roles?: Record<string, readonly AccountName[]>
        }
    }
    /** The settings of the mods this server runs (prepare writes them into settings.d.ts). */
    interface ServerSettings {}

    function defineServer<C extends ServerConfig>(config: C): C
}
