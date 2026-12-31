import { Packr } from "msgpackr"
import type { ContentTable } from "../../../runtime/api/content"
import { Key, type DigestsT } from "../../inputs"

/**
 * What a server's mods declare, as one digest: the table the engine is sent, and the bytes of every
 * picture it names. What the engine's bake draws follows from this and the engine alone, so mods whose
 * code changed and whose content didn't bake nothing again.
 */
export function declared(table: ContentTable, digests: DigestsT): string {
    const { media, ...content } = table
    const key = Key({ digests: digests })
    // packed as the wire packs it (runtime/wire): bytes and maps whole, where JSON would lose them
    key.value("content", new Packr({ useRecords: false, mapsAsObjects: true, variableMapSize: true }).pack(content))
    // by name: where the folder is isn't part of what's drawn
    for (const m of media.filter(m => PICTURE.test(m.name)).toSorted((a, b) => (a.name < b.name ? -1 : 1))) key.file(m.name, m.path)
    return key.end()
}

/** The media a bake composes from (client/render/bake/assets.cpp): sounds, models and views draw nothing. */
const PICTURE = /\.(png|jpg|tga)$/
