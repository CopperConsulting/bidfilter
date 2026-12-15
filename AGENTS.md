# AGENTS.md — bidfilter

Instructions for any agent, model, or person working in this repository.

## Purpose

Single-file C++17 command-line bid filter: reads a bids file (live ops JSON via --data, or the bundled synthetic sample CSV) and prints matching bids as a JSON array on stdout for piping into other tools.

This tool exists to help **Copper Consulting Agency** find, screen, and
track more contracts and bids. Copper Consulting Agency operates as a
prime-and-subcontractor middleman: it wins small public contracts as prime
and subcontracts delivery. Pursuit is **zero-capital**: zero-cost entry
only — no bid bond, performance bond, deposit, paid registration, or
insurance purchase to qualify.

## Hard rules

- **Never submit a bid, send email, or spend money** without the owner's
  explicit approval for that specific action. This tool prepares and
  tracks bid work only; submission always happens outside the tool, after
  owner approval.
- **No invented claims.** Never invent past performance, clients,
  insurance, registrations, certifications, prices, or deployment status.
  State only what is verified in this repository.
- **No real bid data in this repo.** Live data is the real mode and is
  loaded at runtime from outside the repo; bundled sample data is
  synthetic/fictional and is only an offline fallback, clearly labeled.
  Never commit real bid IDs, supplier prices, internal notes, credentials,
  or personal data.
- **Contact/framing:** "Copper Consulting Agency" / "the owner" only.
  Never put the owner's personal name in any file, commit, or repo content.
- **Container-first:** the `Dockerfile` (Docker or Podman) is the default
  way to build and run; native toolchains are the alternative.
- **AI is rules-only by default.** No model backend is required or enabled
  by default. Ollama is strictly opt-in: only enable it when the owner
  explicitly asks, with a heavy warning that it is optional, local-only,
  and never a default dependency. AI output, if any, is a labeled draft
  for human review. No API key, signup, or spend is needed to use this tool.
- **License:** proprietary — see `LICENSE`. All rights reserved by
  Copper Consulting Agency.

## Build, run, test

```bash
make                # build ./bidfilter (g++ -std=c++17 -Wall -Wextra -O2)
make test           # build + test suite against synthetic sample data
```

Run (container-first):

```bash
docker build -t bidfilter .
docker run --rm bidfilter --days 7 bids.csv
# or: podman build -t bidfilter . && podman run --rm bidfilter --days 7 bids.csv
# native alternative: make && ./bidfilter --days 7 bids.csv
```

Builds and tests for changes should pass in GitHub CI
(`.github/workflows/ci.yml`) before merge/push is declared done.

## Collaboration

- Coordinate through the ops repository's `agents/README.md` collaboration
  protocol: self-register there, work in your own section, claim shared
  files before editing them, and log hand-offs so other agents, models,
  and people can pick up the work cold.
- Keep changes small, verified, and honestly described. If a claim cannot
  be verified, say so instead of asserting it.
- Contact: **Copper Consulting Agency** (Baton Rouge, LA).
