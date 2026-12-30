// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/runtime/mods/sidecar/content.h"

// What an item or a block is as arms (sprint 154), as the sidecar sends it (apps/cli's content/arms), checked there.
namespace sidecar::content {

// An item's gun, grenade, detonator or spout, and a gun's moving parts, put on it.
void armsOf(const mp::Value &v, Content::Item &item);
arms::Burst burstOf(const mp::Value &v);
// For the fingerprint.
std::string armsPrinted(const Content::Item &i);
std::string burstPrinted(const arms::Burst &b);

} // namespace sidecar::content
