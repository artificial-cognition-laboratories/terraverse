// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/output/sound/bank.h"
#include "src/client/app/output/sound/device.h"
#include <vorbis/vorbisfile.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <memory>
#include <vector>

namespace audio {

namespace {
// A grain's samples: 16-bit mono, and their rate.
struct Pcm
{
	std::vector<char> data;
	long rate;
};
Pcm decode(const std::filesystem::path &path);
// From an Ogg Vorbis file in memory (a mod's sound, as the server sent it); `what` names it in errors
Pcm decode(const std::string &bytes, const std::string &what);
// From one opened, closing it
Pcm read(OggVorbis_File &file, const std::string &what);
ALuint upload(const Pcm &pcm, const std::string &file);
} // namespace

Bank Bank::load(const std::string &dir)
{
	sound::Catalogue catalogue = sound::Catalogue::open(dir);
	std::unordered_map<std::string, ALuint> buffers;
	std::size_t bytes = 0;
	try {
		for (const sound::Set &s : catalogue.sets())
			for (const sound::Grain &g : s.grains) {
				const Pcm pcm = decode(std::filesystem::path(dir) / g.file);
				buffers[g.file] = upload(pcm, g.file);
				bytes += pcm.data.size();
			}
	} catch (...) {
		for (const auto &[file, buffer] : buffers)
			alDeleteBuffers(1, &buffer);
		throw;
	}
	return Bank(std::move(catalogue), std::move(buffers), bytes);
}

Bank::Bank(sound::Catalogue catalogue, std::unordered_map<std::string, ALuint> buffers, std::size_t bytes) :
	m_catalogue(std::move(catalogue)),
	m_buffers(std::move(buffers)),
	m_bytes(bytes)
{}

Bank::Bank(Bank &&o) noexcept :
	m_catalogue(std::move(o.m_catalogue)),
	m_buffers(std::move(o.m_buffers)),
	m_loose(std::move(o.m_loose)),
	m_media(std::move(o.m_media)),
	m_bytes(o.m_bytes)
{
	o.m_buffers.clear();
	o.m_loose.clear();
	o.m_media.clear();
}

Bank::~Bank()
{
	for (const auto &[file, buffer] : m_buffers)
		alDeleteBuffers(1, &buffer);
	for (const auto &[path, buffer] : m_loose)
		alDeleteBuffers(1, &buffer);
	for (const auto &[name, buffer] : m_media)
		alDeleteBuffers(1, &buffer);
}

ALuint Bank::stored(const std::string &file) const
{
	const auto it = m_buffers.find(file);
	if (it == m_buffers.end())
		throw sound::SoundError("the sound store has no grain " + file);
	return it->second;
}

void Bank::media(const std::string &name, const std::string &bytes)
{
	const Pcm pcm = decode(bytes, name);
	const ALuint buffer = upload(pcm, name);
	m_bytes += pcm.data.size();
	if (const auto it = m_media.find(name); it != m_media.end())
		alDeleteBuffers(1, &it->second); // (sent again: a reconnect)
	m_media[name] = buffer;
}

ALuint Bank::loose(const std::string &path)
{
	if (const auto it = m_loose.find(path); it != m_loose.end())
		return it->second;
	const Pcm pcm = decode(path);
	const ALuint buffer = upload(pcm, path);
	m_bytes += pcm.data.size();
	m_loose[path] = buffer;
	return buffer;
}

namespace {

Pcm decode(const std::filesystem::path &path)
{
	OggVorbis_File file;
	if (ov_fopen(path.string().c_str(), &file) != 0)
		throw sound::SoundError(path.string() + ": not Ogg Vorbis");
	return read(file, path.string());
}

Pcm decode(const std::string &bytes, const std::string &what)
{
	// vorbisfile reads through these from a cursor over the bytes
	struct Cursor
	{
		const std::string &bytes;
		size_t at = 0;
	} cursor{bytes};
	const ov_callbacks callbacks{
		/* read */ [](void *to, size_t size, size_t n, void *c) -> size_t {
			Cursor &k = *static_cast<Cursor *>(c);
			const size_t take = std::min(size * n, k.bytes.size() - k.at);
			std::memcpy(to, k.bytes.data() + k.at, take);
			k.at += take;
			return size ? take / size : 0;
		},
		/* seek */ [](void *c, ogg_int64_t offset, int whence) -> int {
			Cursor &k = *static_cast<Cursor *>(c);
			const ogg_int64_t base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? (ogg_int64_t)k.at : (ogg_int64_t)k.bytes.size();
			if (base + offset < 0 || base + offset > (ogg_int64_t)k.bytes.size())
				return -1;
			k.at = (size_t)(base + offset);
			return 0;
		},
		/* close */ nullptr,
		/* tell */ [](void *c) -> long { return (long)static_cast<Cursor *>(c)->at; },
	};
	OggVorbis_File file;
	if (ov_open_callbacks(&cursor, &file, nullptr, 0, callbacks) != 0)
		throw sound::SoundError(what + ": not Ogg Vorbis");
	return read(file, what);
}

Pcm read(OggVorbis_File &file, const std::string &what)
{
	const std::unique_ptr<OggVorbis_File, int (*)(OggVorbis_File *)> closing(&file, ov_clear);
	const vorbis_info *info = ov_info(&file, -1);
	if (!info || info->channels != 1)
		throw sound::SoundError(what + ": " + std::to_string(info ? info->channels : 0) +
				" channels: a world sound is mono (OpenAL places only mono)");
	Pcm pcm{{}, info->rate};
	char chunk[16384];
	int section;
	for (;;) {
		const long n = ov_read(&file, chunk, sizeof(chunk), 0 /* little-endian */, 2, 1, &section);
		if (n == 0)
			break;
		if (n < 0)
			throw sound::SoundError(what + ": damaged Ogg Vorbis (" + std::to_string(n) + ")");
		pcm.data.insert(pcm.data.end(), chunk, chunk + n);
	}
	if (pcm.data.empty())
		throw sound::SoundError(what + ": no samples");
	return pcm;
}

ALuint upload(const Pcm &pcm, const std::string &file)
{
	ALuint buffer = 0;
	alGenBuffers(1, &buffer);
	alBufferData(buffer, AL_FORMAT_MONO16, pcm.data.data(), static_cast<ALsizei>(pcm.data.size()), static_cast<ALsizei>(pcm.rate));
	if (alGetError() != AL_NO_ERROR) {
		alDeleteBuffers(1, &buffer);
		throw AudioError("OpenAL refused " + file + "'s samples");
	}
	return buffer;
}

} // namespace

} // namespace audio
