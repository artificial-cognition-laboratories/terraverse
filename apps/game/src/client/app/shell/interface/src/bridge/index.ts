import { lookup, type Entry, type ErrorJson } from "../errors"
import { FailureCode, type EngineMessage, type IntentKind, type Intents } from "./types"

export type { Account, Game, AgentRow, AgentsView, AccountProfile, ProfileEdit, ProfileLink, ChatLine, CommandArg, CommandChoice, CommandInfo, Friend, Invite, Player, Presence, Social, BodyCard, BodyCausesWire, BodyKind, CommunityCatalog, RegistryType, RegistrySort, RegistryListing, RegistrySearch, RegistryResults, RegistryCategory, RegistryShelf, RegistryFront, RegistryVersion, RegistryFile, RegistryMod, WorldMod, WorldMods, DockSide, LogLevel, LogLine, PerfCapture, PerfFrame, NetCapture, NetEvent, ServerSummary, InspectorState, WorldInspector, MotionInspector, MotionRole, MotionVariant, FigureInspector, PreviewInspector, PreviewOrbit, PreviewShows, InspectValue, InspectorControl, ServerPlayer, ServerMod, ProcessSample, MemorySample, MemoryProcess, MemoryOwner, TraceMark, CommunityTexture, CommunityWorld, CreativeItem, ItemFaces, LocalMod, LocalServer, RememberedProfile, EngineMessage, IntentKind, Intents, ItemInfo, ItemArmour, ItemTool, Loading, LoadingStage, MatterElement, MatterMixture, MatterReaction, MatterBlend, MatterBlendKind, MatterState, MatterStructure, MatterSubstance, Mode, PlanetariumBody, PlanetariumCell, PlanetariumMarker,
    PlanetariumFlight,
    PlanetariumShot,
    PlanetariumHover, BodyLandWire, SystemBodyWire, SystemWire, UpdateCheck, PlanetariumLayer, PlanetariumMessage, PlanetariumPlace, PlanetariumViewport, PublicServer, MoveScene, MoveState, ReliefState, FloraGene, FloraLineage, FloraLook, FloraSite, FloraState, SceneKind, SandboxBlock, SandboxFrame, SandboxSpec, SceneRect, ScreenName, ServerDirectory, NodePos, SlotRef, Stack, StateSections, ToolId, BrushId, JointId, ActionId, Ask, UiEvent, UiEvents, UiValues, ModPanel, ModPiece, FilmOver, FilmState, World } from "./types"
export type { LabCamera, LabGroup, LabIntents, LabKnob, LabKnobs, LabLook, LabPlace, LabProfile, LabReading } from "./lab"
export type { EffectsIntents, EffectsMotion, EffectsScene, EffectsState, EffectsStats } from "./effects"
export type { Herb, HerbGene, HerbgenIntents, HerbgenState, HerbLayout, HerbPainted, HerbPicture } from "./herbgen"
export type { MaterialsDef, MaterialsInclusion, MaterialsIntents, MaterialsMineral, MaterialsPlace, MaterialsState, MaterialsStyle, MaterialsTile } from "./materials"
export type { SoundBedScene, SoundCandidate, SoundGrain, SoundHeard, SoundIntents, SoundLibraryEntry, SoundPace, SoundSet, SoundState } from "./sound"
export type { FaunagenFavourite, FaunagenFlying, FaunagenGene, FaunagenIntents, FaunagenSpecimen, FaunagenState, FaunagenWalking } from "./faunagen"
export type { FloragenFavourite, FloragenGene, FloragenIntents, FloragenLook, FloragenSize, FloragenSpecimen, FloragenState } from "./floragen"
export { ACTION_IDS, BRUSH_IDS, FailureCode, RAIL_BRUSHES, TOOL_IDS } from "./types"

type Listener = (message: EngineMessage) => void

export class BridgeError extends Error {
    /** The engine's err::Error, when it sent one (every refusal, and every failure it caught). */
    readonly error: ErrorJson | undefined
    /** Its catalogue entry, by code: the title and description to show (undefined for a code this build lacks). */
    readonly entry: Entry | undefined

    constructor(readonly kind: IntentKind, readonly code: number, text: string) {
        const error = parseError(text)
        const entry = error ? lookup(error.code) : undefined
        super(error ? headline(error, entry) : text)
        this.error = error
        this.entry = entry
    }

    /** The engine said no for a reason the player should read. */
    get refused() {
        return this.code === FailureCode.Refused
    }
}

// A failure's text is an err::Error's JSON (shell/bridge/bridge.cpp: deliverFailure), or plain words for the
// bridge's own (a malformed intent, one nothing answers)
function parseError(text: string): ErrorJson | undefined {
    if (!text.startsWith("{")) return undefined
    const parsed: unknown = JSON.parse(text)
    if (typeof parsed !== "object" || parsed === null || typeof (parsed as ErrorJson).code !== "string") {
        throw new Error(`the engine's failure isn't an error: ${text}`)
    }
    return parsed as ErrorJson
}

// What the player reads: the catalogue's title (this build's words, else the engine's), and the detail
function headline(error: ErrorJson, entry: Entry | undefined): string {
    const title = entry?.title ?? error.title
    return error.detail ? `${title}: ${error.detail}` : title
}

/** The UI's only line to the engine: intents out, engine messages in. */
export function Bridge() {
    const listeners = new Set<Listener>()
    const query = window.terraQuery

    window.__terra = {
        receive: (message) => listeners.forEach((listener) => listener(message)),
    }

    return {
        connected: query !== undefined,
        send<K extends IntentKind>(kind: K, request: Intents[K]["request"]): Promise<Intents[K]["response"]> {
            if (!query) throw new Error("Bridge is not connected: not running inside the engine")
            return new Promise((resolve, reject) => {
                query({
                    request: JSON.stringify({ ...request, kind: kind }),
                    onSuccess: (response) => resolve(JSON.parse(response)),
                    onFailure: (code, message) => reject(new BridgeError(kind, code, message)),
                })
            })
        },
        on(listener: Listener) {
            listeners.add(listener)
            return () => listeners.delete(listener)
        },
    }
}

export type BridgeHandle = ReturnType<typeof Bridge>
