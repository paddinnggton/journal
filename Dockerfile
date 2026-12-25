FROM debian:bookworm-slim AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    gcc make libsqlite3-dev libc6-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY Makefile ./
COPY include ./include
COPY src ./src

RUN make

FROM debian:bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    libsqlite3-0 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY --from=builder /app/build/journal_todo ./journal_todo
COPY public ./public

RUN mkdir -p /data

ENV HOST=0.0.0.0
ENV PORT=8080
ENV DB_PATH=/data/app.db

EXPOSE 8080
CMD ["./journal_todo"]
