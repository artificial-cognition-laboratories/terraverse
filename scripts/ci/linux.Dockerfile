# The release's Linux machine, for scripts/ci/linux.sh: Ubuntu 22.04 with what GitHub's runner
# already has (git, make, curl, bun), then the release's own packages.
FROM oven/bun:1.4.0 AS bun
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
	ca-certificates curl git make bzip2 pkg-config rsync file
COPY --from=bun /usr/local/bin/bun /usr/local/bin/bun
COPY deps-linux.sh /tmp/deps-linux.sh
RUN bash /tmp/deps-linux.sh build && bash /tmp/deps-linux.sh desktop
