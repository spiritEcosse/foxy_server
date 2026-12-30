ARG BRANCH_NAME=dev
FROM ghcr.io/shevchenkcoigor/foxy_server_build:${BRANCH_NAME} AS builder

COPY --chown=1000:1000 . /src
WORKDIR /src

RUN cmake --preset ninja-prod && cmake --build --preset ninja-prod

FROM debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979 AS runtime

ENV TZ=Europe/Madrid

RUN apt-get update && \
    apt-get install -y --no-install-recommends \
        ca-certificates \
        tzdata \
        libpq5 \
        libssl3 \
        zlib1g \
        libunistring5 \
        wget \
        curl \
    && ln -snf /usr/share/zoneinfo/$TZ /etc/localtime && echo $TZ > /etc/timezone \
    && rm -rf /var/lib/apt/lists/* \
    && curl -fsSL https://claude.ai/install.sh | bash \
    && ln -s /root/.local/bin/claude /usr/local/bin/claude

# libc++ runtime — binary links against libc++.so.1 (built with -stdlib=libc++)
RUN --mount=type=bind,from=builder,source=/usr/lib,target=/builder-lib \
    find /builder-lib -name "libc++.so.1*" -o -name "libc++abi.so.1*" \
    | xargs -I{} cp {} /usr/lib/ && ldconfig

WORKDIR /app

# The release pinned and verified in Dockerfile.build, so migrations run with the version the tests use.
COPY --from=builder /usr/local/bin/atlas /usr/local/bin/atlas

COPY --from=builder /src/build/prod/foxy_server /app/foxy_server
COPY atlas.hcl /app/atlas.hcl
COPY migrations /app/migrations
RUN chmod +x /app/foxy_server

EXPOSE 8080

HEALTHCHECK --interval=30s --timeout=5s --start-period=10s --retries=3 \
    CMD wget -qO- http://localhost:8080/ || exit 1

CMD ["/app/foxy_server"]
