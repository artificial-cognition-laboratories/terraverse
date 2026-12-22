// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/output/sound/bank.h"
#include "src/client/app/output/sound/device.h"
#include <vorbis/vorbisfile.h>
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
	m_bytes(o.m_bytes)
{
	o.m_buffers.clear();
	o.m_loose.clear();
}

Bank::~Bank()
{
	for (const auto &[file, buffer] : m_buffers)
		alDeleteBuffers(1, &buffer);
	for (const auto &[path, buffer] : m_loose)
		alDeleteBuffers(1, &buffer);
}

ALuint Bank::stored(const std::string &file) const
{
	const auto it = m_buffers.find(file);
	if (it == m_buffers.end())
		throw sound::SoundError("the sound store has no grain " + file);
	return it->second;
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
	const std::unique_ptr<OggVorbis_File, int (*)(OggVorbis_File *)> closing(&file, ov_clear);
	const vorbis_info *info = ov_info(&file, -1);
	if (!info || info->channels != 1)
		throw sound::SoundError(path.string() + ": " + std::to_string(info ? info->channels : 0) +
				" channels: a world sound is mono (OpenAL places only mono)");
	Pcm pcm{{}, info->rate};
	char chunk[16384];
	int section;
	for (;;) {
		const long n = ov_read(&file, chunk, sizeof(chunk), 0 /* little-endian */, 2, 1, &section);
		if (n == 0)
			break;
		if (n < 0)
			throw sound::SoundError(path.string() + ": damaged Ogg Vorbis (" + std::to_string(n) + ")");
		pcm.data.insert(pcm.data.end(), chunk, chunk + n);
	}
	if (pcm.data.empty())
		throw sound::SoundError(path.string() + ": no samples");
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
