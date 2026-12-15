# bidfilter — bid filter with JSON output (C++17)

A command-line tool by **Copper Consulting Agency** (Baton Rouge, LA)
for the real day-to-day bidding workflow: read a bids file and print
the matching ones as a JSON array on stdout — ready to pipe into other
tools. A business tool.

Status: built and tested locally on 2026-12-06, and proven against
bundled sample data (8 sample CSV rows plus 6 sample JSON entries).
**Not deployed** — there is no hosted version, no live data feed, and
no claim of past use. The tool never submits a bid anywhere.

Sample data — Dec 10, 2026: the bundled `bids.csv` and
`test-data/sample-bids.json` are fictional sample data for offline
demo and testing only. No real bids, suppliers, prices, or dates.

## Business objective

Built for **Copper Consulting Agency**, a prime-and-subcontractor
(middleman) operation: win small public contracts and bids as prime, then
subcontract delivery. The tool supports finding, screening, and tracking
contracts and bids at **zero capital** — zero-cost entry only, with no bid
bond, deposit, paid registration, or insurance purchase required to pursue
an opportunity. It never submits a bid.

## What it does

- `--data FILE` — **LIVE DATA**: read a bids file in the ops JSON
  shape (a flat array of objects with `id`, `title`, `agency`, `due`
  (RFC3339), `kind`, `status`, plus optional `notes`, `file`,
  `priority`). The mode and entry count are printed on stderr, e.g.
  `LIVE DATA: 6 entries from test-data/sample-bids.json`, so stdout stays pure
  JSON. The JSON reader is hand-rolled, standard library only, no new
  dependencies; it tolerates missing optional fields and fails with a
  clear error on malformed input or a missing required field.
- Without `--data`, the bundled `bids.csv` is used instead and stderr
  says `SAMPLE DATA: ... (bundled sample CSV — not live bids)`. The
  sample CSV is fictional data for offline demo and testing only.
- `--days N` — include only bids due within N days of the reference date
  (`0` = due today; overdue bids are never included with this filter).
- `--keyword STR` — include only bids whose title, agency, or category
  (CSV category / JSON kind) contains STR (case-insensitive).
- `--as-of YYYY-MM-DD` — reference date for the day count (default: today).
  This is what makes the tests deterministic.
- Output is a JSON array of objects, in file order, one per matching bid:

```json
[
  {
    "id": "1000000002",
    "title": "Utility Flow Meters",
    "agency": "State Transport Dept",
    "due_date": "2026-12-09",
    "amount": 41250.00,
    "days_until": 3,
    "category": "Supplies"
  }
]
```

In live (`--data`) mode there is no amount in the source file, so
`"amount"` is `null`, `"category"` holds the ops kind, and each
object also carries `"status"` (the ops status, e.g. `"target"`).

- No matches prints an empty array (`[]` on its own lines). Exits
  non-zero with an error message on a missing file, a malformed row
  or JSON entry (wrong field count, bad date, bad amount, missing
  required field), or a bad option.

## Portal coverage

The tool does not log in to any portal and never fetches anything over
the network — it reads bids from a file.

- **LaPAC** — public, no login. LaPAC listings can be imported into
  a bids file in the ops JSON shape, so `--data` on that file is
  live-capable for LaPAC.
- **BidNet Direct, BidExpress, Source Louisiana / SupplierOne** —
  login-gated. The tool reads their bids only as rows imported into
  a bids file in the ops JSON shape; it does not log in or fetch them
  directly.

## Run in a container (recommended)

The default way to run bidfilter is in a container. One `Dockerfile`
serves both Docker and Podman — no compose file (single-binary CLI),
no secrets or keys anywhere in the image.

```sh
# Build the image (pick one engine)
docker build -t bidfilter .
# or:
podman build -t bidfilter .

# SAMPLE: bids due within the next 7 days (bundled sample CSV is in the image)
docker run --rm bidfilter --days 7 bids.csv
# or:
podman run --rm bidfilter --days 7 bids.csv

# LIVE: mount a bids file into the container
docker run --rm -v $(pwd)/test-data/sample-bids.json:/data/bids.json \
  bidfilter --data /data/bids.json --days 7
# or:
podman run --rm -v $(pwd)/test-data/sample-bids.json:/data/bids.json \
  bidfilter --data /data/bids.json --days 7
```

The image is a two-stage build: g++ compiles the binary in the build
stage, and the final image is a minimal Debian slim image holding just
the binary and the bundled sample CSV.

> Image-build status (2026-12-06): the Dockerfile has **not** been
> build-verified on this machine — no Docker or Podman engine is
> installed here (`which docker podman` finds neither), and no engine
> was installed for this check. Build it on a machine with an engine
> before trusting the image.

## Build natively (alternative)

If you would rather run without a container, build with the native
toolchain instead:

```sh
g++ -std=c++17 -Wall -Wextra -O2 -o bidfilter bidfilter.cpp
# or: make
```

Standard library only — no external dependencies, no network. Tested
with g++ 13.3.0 on Ubuntu 24.04. Compiles with no warnings under
`-Wall -Wextra`.

## Run

```sh
# LIVE: all bids in the sample JSON file as JSON (reference date = today)
./bidfilter --data test-data/sample-bids.json

# LIVE: bids due within the next 7 days, as of 2026-12-06 (3 of 6)
./bidfilter --as-of 2026-12-06 --days 7 --data test-data/sample-bids.json

# LIVE: bids mentioning "salt", as of 2026-12-06, piped to a JSON pretty-printer (2 of 6)
./bidfilter --as-of 2026-12-06 --keyword salt --data test-data/sample-bids.json | python3 -m json.tool

# SAMPLE: all bids in the bundled sample file as JSON (reference date = today)
./bidfilter bids.csv

# SAMPLE: bids due within the next 7 days
./bidfilter --days 7 bids.csv

# Any bids CSV of the same format
./bidfilter --days 14 /path/to/other-bids.csv
```

A bids file is read by path only — it is not copied into this
product.

## Test

```sh
./test.sh
# or: make test
```

The script rebuilds the binary and runs eleven checks with a fixed
reference date (`--as-of 2026-12-06`): byte-for-byte diff of the JSON
for a 7-day window and for a keyword search, an empty array for no
matches, JSON validity via `python3 -m json.tool`, a missing file
(must exit non-zero), and a bad amount (must exit non-zero) against
the bundled sample CSV — plus five checks against the bundled sample JSON
via `--data`: 6 sample entries with the LIVE DATA banner and
`"amount": null`, 3 bids due within 7 days, keyword `salt` (2 bids,
ids and statuses verified), malformed JSON and a missing required
field (both must exit non-zero), and a minimal JSON entry with only
the required fields (must be accepted, byte-for-byte diff). It exits
non-zero on the first mismatch.

## Repository

This product lives in its own repo in the Copper Consulting
organization, `github.com/CopperConsulting/bidfilter`, part of the
Copper Consulting Agency bid-tool suite.
All GitHub work uses that organization — never a personal account.

## Sample data

`bids.csv` is **sample data only** — fictional bids written for
demonstration and testing, clearly labeled as such in the file header.
IDs, titles, agencies, dates, and amounts are invented examples in the
style of Louisiana state bids. They are not real solicitations and not
past awards.

## Files

| File | Purpose |
| --- | --- |
| `bidfilter.cpp` | The tool (single C++17 source file) |
| `bids.csv` | Bundled sample bids (labeled sample data) |
| `test-data/sample-bids.json` | Bundled sample bids in the ops JSON shape (for `--data` demos and tests) |
| `test.sh` | Test suite (build + 11 checks) |
| `Makefile` | `make`, `make test`, `make clean` |
| `Dockerfile` | Container image (Docker or Podman, same file) |
| `PROOF.md` | Actual terminal output of the compile, test, and demo runs |
