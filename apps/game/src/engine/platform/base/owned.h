// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <memory>

// A T the engine holds but never sees whole (a client's mesh of a map block, a block's draw data), owned and
// dropped by the function whoever made it handed in. So the engine keeps it without including the client.
template <typename T>
struct Dropper
{
	void (*drop)(T *) = nullptr;
	void operator()(T *p) const { drop(p); }
};

template <typename T>
using Owned = std::unique_ptr<T, Dropper<T>>;

// One owned, made by the side that knows T: `own(new T(...))`.
template <typename T>
Owned<T> own(T *p)
{
	return Owned<T>(p, Dropper<T>{ [](T *q) { delete q; } });
}
