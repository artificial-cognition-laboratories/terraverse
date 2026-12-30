// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/runtime/mods/sidecar/content.h"

// What of an item is drawn in cells (sprints 132, 205, 208): in the hand, on the body, a gun's parts. Each throws Error
// naming the item and what's wrong.
namespace sidecar::content {

// { size, palette, cells, grain, hold }
voxels::Voxels voxelsOf(const std::string &item, const mp::Value &v);
// What it is worn: { bone, at, voxels }[], a bone its place in worn::BONES
std::vector<worn::Piece> fittedOf(const std::string &item, const mp::Value &v);
// A gun's parts: { part, at, by, about, turn, voxels }[], a part its place in arms::works::Part
std::vector<moving::Piece> movingOf(const std::string &item, const mp::Value &v);
// [x, y, z]
std::array<float, 3> three(const std::string &item, const mp::Value &v);
// A name, or nil
std::optional<std::string> nameOr(const mp::Value &v);
// As bytes, for the fingerprint
std::string serialized(const voxels::Voxels &v);

} // namespace sidecar::content
