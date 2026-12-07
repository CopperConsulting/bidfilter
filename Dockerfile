# bidfilter — container image (works with Docker or Podman; same file)
# Build stage: compile the single C++17 source with g++.
FROM gcc:13-bookworm AS build
WORKDIR /src
COPY bidfilter.cpp Makefile ./
RUN make

# Final stage: minimal runtime image — just the static-ish binary
# (dynamically linked against libstdc++; debian-slim provides it)
# plus the bundled sample CSV. No secrets, no keys, no network use.
FROM debian:bookworm-slim
WORKDIR /app
COPY --from=build /src/bidfilter /app/bidfilter
COPY bids.csv /app/bids.csv
ENTRYPOINT ["./bidfilter"]
