# Builds and runs the PayBloom C++ backend as a single container.
# Works on Railway, Render, Fly.io, or any Docker-based host.

FROM ubuntu:24.04 AS build

RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ cmake make libsqlite3-dev libssl-dev ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY . .

RUN mkdir -p build && cd build \
    && cmake .. -DCMAKE_BUILD_TYPE=Release \
    && make -j"$(nproc)"

# ---- Runtime stage: a slimmer image with only what's needed to run ----
FROM ubuntu:24.04

RUN apt-get update && apt-get install -y --no-install-recommends \
    libsqlite3-0 libssl3 ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY --from=build /app/build/paybloom ./paybloom
COPY --from=build /app/templates ./templates
COPY --from=build /app/public ./public

# Railway/Render set PORT themselves; 8080 is just the local default.
ENV PORT=8080
EXPOSE 8080

CMD ["./paybloom"]
