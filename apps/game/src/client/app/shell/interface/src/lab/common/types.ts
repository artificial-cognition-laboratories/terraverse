import type { Ref, ShallowRef } from "vue"

/** What a lab says of a gene: `grown` is what its specimen made of it, where that differs (a plant's site). */
export type LabGene = { label: string; lo: number; hi: number; whole: boolean; value: number; grown: number; held: boolean; kindLo?: number; kindHi?: number }

/** A favourite as a lab's shelf lists it (lab/common/shelf.h): `about` is what the lab says of it at a glance. */
export type LabFavourite<About> = { id: string; note: string; saved: string; about: About; thumb: string | null }

/** What the favourites panel needs of a lab's handle. */
export type ShelfHandle<About> = {
    favourites: ShallowRef<LabFavourite<About>[] | null>
    problem: Ref<string | null>
    favourite: (note: string) => Promise<void>
    note: (id: string, text: string) => Promise<void>
    remove: (id: string) => Promise<void>
    entry: (id: string) => Promise<string | null>
    /** A favourite made part of the game (sprint 176: a plant species); a lab that can't, leaves it out. */
    toGame?: (id: string) => Promise<void>
}
