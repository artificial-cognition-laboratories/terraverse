# The release's Linux machine, for scripts/ci/linux.sh: Ubuntu 22.04 with what GitHub's runner
# already has (git, make, curl, bun, its own CMake), then the release's own packages.
FROM oven/bun:1.4.0 AS bun
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
	ca-certificates curl git make bzip2 pkg-config rsync file
COPY --from=bun /usr/local/bin/bun /usr/local/bin/bun
COPY deps-linux.sh /tmp/deps-linux.sh
RUN bash /tmp/deps-linux.sh build && bash /tmp/deps-linux.sh desktop
# The runner's CMake, ahead of apt's 3.22 on PATH as it is there (the ubuntu22 image's readme;
# bump it with the image). 3.22 builds CEF's wrapper as gnu++17, after CEF's own -std=c++20,
# and fails where the release doesn't (2026-12-12).
ARG CMAKE=3.31.6
ARG CMAKE_SHA256=5a1133ff103c71eb5120e2cc3de922733e7d8a26a98ae716397e8676adb367bf
RUN curl -fsSL -o /tmp/cmake.tar.gz \
		"https://github.com/Kitware/CMake/releases/download/v$CMAKE/cmake-$CMAKE-linux-x86_64.tar.gz" \
	&& echo "$CMAKE_SHA256  /tmp/cmake.tar.gz" | sha256sum -c - \
	&& tar -xzf /tmp/cmake.tar.gz -C /usr/local --strip-components=1 \
	&& rm /tmp/cmake.tar.gz
