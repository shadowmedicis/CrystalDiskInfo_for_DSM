# Native development image: engine unit tests and UI tooling (runs on the host architecture).
FROM debian:12-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
      g++ make python3 ca-certificates smartmontools xxd file curl sudo procps \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
