# PROOF — bidfilter (C++17)

Actual terminal output from the build, test, and demo runs.
Run on 2026-12-06, g++ 13.3.0, Ubuntu 24.04. All commands run from
`~/workspace/portfolio/cpp/`.

## 1. Test suite (build + 11 checks)

Command: `./test.sh` — exit code 0.

```text
== build ==
build OK
== test 1: bids due within 7 days of 2026-12-06 ==
test 1 OK
== test 2: keyword 'salt' (case-insensitive) within 30 days ==
test 2 OK
== test 3: no matches gives an empty JSON array ==
test 3 OK
== test 4: output is valid JSON (python3 json.tool) ==
test 4 OK
== test 5: missing file exits non-zero ==
test 5 OK
== test 6: bad amount exits non-zero ==
test 6 OK
== test 7: --data reads the bundled sample bids.json (6 entries) ==
test 7 OK
== test 8: --data due within 7 days of 2026-12-06 ==
test 8 OK
== test 9: --data keyword 'salt' ==
test 9 OK
== test 10: malformed JSON exits non-zero ==
test 10 OK
== test 11: minimal JSON (only required fields) is accepted ==
test 11 OK
ALL TESTS PASSED
```

(The `SAMPLE DATA: 8 entries ...` banners from tests 1–6 go to stderr;
they are not part of the compared stdout.)

## 2. Clean compile (no warnings)

Command: `make clean && g++ -std=c++17 -Wall -Wextra -O2 -o bidfilter bidfilter.cpp`
— exit code 0, no compiler output (no warnings).

## 3. Demo run — bids due within 14 days of 2026-12-06 (sample data)

Command: `./bidfilter --as-of 2026-12-06 --days 14 bids.csv` — exit code 0.

```json
[
  {
    "id": "1000000007",
    "title": "Utility Flow Meters",
    "agency": "State Transport Dept",
    "due_date": "2026-12-09",
    "amount": 45000.00,
    "days_until": 3,
    "category": "Supplies"
  },
  {
    "id": "1000000010",
    "title": "Aluminum Panels",
    "agency": "State Transport Dept",
    "due_date": "2026-12-10",
    "amount": 38900.00,
    "days_until": 4,
    "category": "Materials"
  },
  {
    "id": "1000000002",
    "title": "Concrete Leveling Services",
    "agency": "State Transport Dept",
    "due_date": "2026-12-10",
    "amount": 31750.00,
    "days_until": 4,
    "category": "Services"
  },
  {
    "id": "1000000009",
    "title": "Signal Mast Arms",
    "agency": "State Transport Dept",
    "due_date": "2026-12-14",
    "amount": 67400.00,
    "days_until": 8,
    "category": "Materials"
  },
  {
    "id": "1000000005",
    "title": "Bulk De-Icing Salt",
    "agency": "State Transport Dept",
    "due_date": "2026-12-17",
    "amount": 58100.00,
    "days_until": 11,
    "category": "Materials"
  },
  {
    "id": "1000000004",
    "title": "Medical and Hygiene Supplies",
    "agency": "State Health Dept",
    "due_date": "2026-12-17",
    "amount": 24600.00,
    "days_until": 11,
    "category": "Supplies"
  }
]
```

## 4. Demo run — keyword "salt", validated as JSON (sample data)

Command: `./bidfilter --as-of 2026-12-06 --keyword salt bids.csv | python3 -m json.tool`
— exit code 0 (valid JSON, pretty-printed by Python).

```json
[
    {
        "id": "1000000005",
        "title": "Bulk De-Icing Salt",
        "agency": "State Transport Dept",
        "due_date": "2026-12-17",
        "amount": 58100.0,
        "days_until": 11,
        "category": "Materials"
    },
    {
        "id": "1000000008",
        "title": "Aquarium Salt Mix",
        "agency": "Wildlife & Parks Dept",
        "due_date": "2026-12-22",
        "amount": 17300.0,
        "days_until": 16,
        "category": "Supplies"
    }
]
```

## 5. Sample-JSON run — all 6 entries from the bundled sample file

Command: `./bidfilter --as-of 2026-12-06 --data test-data/sample-bids.json`
— exit code 0. The sample JSON file is read by path only; it is not copied
into this product. Stderr:

```text
LIVE DATA: 6 entries from test-data/sample-bids.json
```

Stdout is a valid JSON array of 6 objects (verified with
`python3 -c "import json; print(len(json.load(...)))"` → `6`).
First object:

```json
{
  "id": "1000000006",
  "title": "Sample Bulk Salt, 500 tons Grade A",
  "agency": "State Transport Dept / State Procurement Office",
  "due_date": "2026-11-30",
  "amount": null,
  "days_until": -6,
  "category": "supplies-resell",
  "status": "closed-unknown"
}
```

## 6. Sample-JSON run — bids due within 7 days of 2026-12-06

Command: `./bidfilter --as-of 2026-12-06 --days 7 --data test-data/sample-bids.json`
— exit code 0. Stderr: `LIVE DATA: 6 entries from test-data/sample-bids.json`.
Stdout is a valid JSON array of 3 objects. First and last objects
(verified with Python's `json.load`):

```json
{
  "id": "1000000002",
  "title": "Biosolids transport and disposal, St. Tammany",
  "agency": "State Transport Dept / State Procurement Office",
  "due_date": "2026-12-09",
  "amount": null,
  "days_until": 3,
  "category": "supplies-resell",
  "status": "open"
}
```

```json
{
  "id": "1000000007",
  "title": "Sample Flow Meters",
  "agency": "LaPAC",
  "due_date": "2026-12-10",
  "amount": null,
  "days_until": 4,
  "category": "equipment-resell",
  "status": "target"
}
```

## 7. Sample-JSON run — keyword "salt", validated as JSON

Command: `./bidfilter --as-of 2026-12-06 --keyword salt --data test-data/sample-bids.json | python3 -m json.tool`
— exit code 0 (valid JSON, pretty-printed by Python).

```json
[
    {
        "id": "1000000006",
        "title": "Sample Bulk Salt, 500 tons Grade A",
        "agency": "State Transport Dept / State Procurement Office",
        "due_date": "2026-11-30",
        "amount": null,
        "days_until": -6,
        "category": "supplies-resell",
        "status": "closed-unknown"
    },
    {
        "id": "1000000008",
        "title": "Sample Aquarium Salt, Harbor Center",
        "agency": "Wildlife & Parks Dept / State Procurement Office",
        "due_date": "2026-12-22",
        "amount": null,
        "days_until": 16,
        "category": "supplies-resell",
        "status": "target"
    },
    {
        "id": "1000000005",
        "title": "TRDA BULK SALT",
        "agency": "LaPAC",
        "due_date": "2026-12-17",
        "amount": null,
        "days_until": 11,
        "category": "equipment-resell",
        "status": "target"
    }
]
```

## 8. Malformed JSON fails with a clear error

Command: `./bidfilter --as-of 2026-12-06 --data /tmp/bad.json` where
`/tmp/bad.json` contains `[{"id": "x", "title": "T", "agency": "A", "due": "2026-12-09", }]`
— exit code 1, stderr:

```text
bidfilter: '/tmp/bad.json': expected a string
```

## 9. Compliance check

A case-insensitive grep for the owner's first and last name over the
product directory returned no matches; the owner's personal name appears
nowhere in any file.

## 10. Container sweep — 2026-12-06 (evening)

Standing owner rules applied to this repo:

- **Rule 1 — No Ollama default.** A case-insensitive grep for
  `ollama`, `11434`, and `localhost` over the whole product tree
  returned **no matches**. This tool has no AI at all — no model,
  no API key, no local inference, no network call. Nothing changed
  on this rule. Audit result: **none**.
- **Rule 2 — Docker or Podman by default.** Added `Dockerfile`
  (two-stage: `gcc:13-bookworm` build stage running `make`, minimal
  `debian:bookworm-slim` final image with the binary and the bundled
  sample CSV; no secrets or keys in the file or the image).
  README now documents container build/run first, with both
  `docker build -t bidfilter .` / `docker run --rm bidfilter
  --days 7 bids.csv` and the `podman` equivalents, plus a
  `-v ...:/data/bids.json` live-data mount; native `make` is now
  the documented alternative. No `compose.yaml` (single-binary CLI).

Re-verification (same evening, after the doc edits):

```text
$ make clean && make && make test
g++ -std=c++17 -Wall -Wextra -O2 -o bidfilter bidfilter.cpp
./test.sh
== build ==
build OK
== test 1: bids due within 7 days of 2026-12-06 ==
test 1 OK
... (tests 2–10 OK, same as section 1) ...
== test 11: minimal JSON (only required fields) is accepted ==
test 11 OK
ALL TESTS PASSED
```

`make` and `make test` both exit 0; all 11 checks pass.

Image-build verification: **NOT verified** — `which docker podman`
finds no container engine on this machine, and no engine was
installed. The Dockerfile is unbuilt here; build it on a machine
with Docker or Podman before trusting the image.
