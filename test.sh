#!/bin/sh
# Test suite for bidfilter (C++17).
# Builds the binary, then runs it against the bundled sample CSV with a
# fixed reference date (--as-of 2026-12-06) so results are deterministic.
# Output is compared byte-for-byte against expected JSON.
# Exits non-zero on the first mismatch.
set -e
cd "$(dirname "$0")"

fail() { echo "FAIL: $1" >&2; exit 1; }

echo "== build =="
g++ -std=c++17 -Wall -Wextra -O2 -o bidfilter bidfilter.cpp
echo "build OK"

echo "== test 1: bids due within 7 days of 2026-12-06 =="
./bidfilter --as-of 2026-12-06 --days 7 bids.csv > /tmp/bidfilter-t1.json
cat > /tmp/bidfilter-t1.expected <<'EOF'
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
  }
]
EOF
diff /tmp/bidfilter-t1.expected /tmp/bidfilter-t1.json || fail "test 1 output mismatch"
echo "test 1 OK"

echo "== test 2: keyword 'salt' (case-insensitive) within 30 days =="
./bidfilter --as-of 2026-12-06 --days 30 --keyword SALT bids.csv > /tmp/bidfilter-t2.json
cat > /tmp/bidfilter-t2.expected <<'EOF'
[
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
    "id": "1000000008",
    "title": "Aquarium Salt Mix",
    "agency": "Wildlife & Parks Dept",
    "due_date": "2026-12-22",
    "amount": 17300.00,
    "days_until": 16,
    "category": "Supplies"
  }
]
EOF
diff /tmp/bidfilter-t2.expected /tmp/bidfilter-t2.json || fail "test 2 output mismatch"
echo "test 2 OK"

echo "== test 3: no matches gives an empty JSON array =="
./bidfilter --as-of 2026-12-06 --days 0 bids.csv > /tmp/bidfilter-t3.json
printf '[\n]\n' > /tmp/bidfilter-t3.expected
diff /tmp/bidfilter-t3.expected /tmp/bidfilter-t3.json || fail "test 3 output mismatch"
echo "test 3 OK"

echo "== test 4: output is valid JSON (python3 json.tool) =="
./bidfilter --as-of 2026-12-06 bids.csv | python3 -m json.tool > /dev/null || fail "test 4: invalid JSON"
echo "test 4 OK"

echo "== test 5: missing file exits non-zero =="
if ./bidfilter --as-of 2026-12-06 no-such-file.csv 2>/dev/null; then
    fail "test 5: expected non-zero exit for missing file"
fi
echo "test 5 OK"

echo "== test 6: bad amount exits non-zero =="
printf 'id,title,agency,due_date,amount,category\n1,Bad,State Transport Dept,2026-12-09,abc,Supplies\n' > /tmp/bidfilter-bad.csv
if ./bidfilter --as-of 2026-12-06 /tmp/bidfilter-bad.csv 2>/dev/null; then
    fail "test 6: expected non-zero exit for bad amount"
fi
rm -f /tmp/bidfilter-bad.csv /tmp/bidfilter-t*.json /tmp/bidfilter-t*.expected
echo "test 6 OK"

echo "== test 7: --data reads the bundled sample bids.json (6 entries) =="
OPS="$HOME/workspace/sample-data/bids.json"
./bidfilter --as-of 2026-12-06 --data "$FIXTURE" 2>/tmp/bidfilter-banner.txt > /tmp/bidfilter-t7.json
count=$(python3 -c "import json; print(len(json.load(open('/tmp/bidfilter-t7.json'))))")
[ "$count" = "168" ] || fail "test 7: expected 168 entries, got $count"
grep -q "LIVE DATA: 168 entries from $OPS" /tmp/bidfilter-banner.txt || { cat /tmp/bidfilter-banner.txt; fail "test 7: missing LIVE DATA banner"; }
grep -q '"amount": null' /tmp/bidfilter-t7.json || fail "test 7: live entries must have amount null"
echo "test 7 OK"

echo "== test 8: --data due within 7 days of 2026-12-06 =="
./bidfilter --as-of 2026-12-06 --days 7 --data "$FIXTURE" 2>/dev/null > /tmp/bidfilter-t8.json
count=$(python3 -c "import json; print(len(json.load(open('/tmp/bidfilter-t8.json'))))")
[ "$count" = "41" ] || fail "test 8: expected 41 entries, got $count"
echo "test 8 OK"

echo "== test 9: --data keyword 'salt' =="
./bidfilter --as-of 2026-12-06 --keyword salt --data "$FIXTURE" 2>/dev/null > /tmp/bidfilter-t9.json
count=$(python3 -c "import json; print(len(json.load(open('/tmp/bidfilter-t9.json'))))")
[ "$count" = "3" ] || fail "test 9: expected 3 entries, got $count"
python3 - <<'EOF' || fail "test 9: expected ids/statuses not found"
import json
d = json.load(open('/tmp/bidfilter-t9.json'))
ids = {e['id'] for e in d}
assert ids == {'1000000006', '1000000008', '1000000010'}, ids
assert all(e['amount'] is None for e in d)
assert {e['status'] for e in d} == {'closed-unknown', 'target'}
EOF
echo "test 9 OK"

echo "== test 10: malformed JSON exits non-zero =="
printf '[{"id": "x", "title": "T", "agency": "A", "due": "2026-12-09", }]' > /tmp/bidfilter-bad.json
if ./bidfilter --as-of 2026-12-06 --data /tmp/bidfilter-bad.json 2>/dev/null; then
    fail "test 10: expected non-zero exit for malformed JSON"
fi
printf '[{"id": "x", "title": "T", "agency": "A"}]' > /tmp/bidfilter-nodue.json
if ./bidfilter --as-of 2026-12-06 --data /tmp/bidfilter-nodue.json 2>/dev/null; then
    fail "test 10: expected non-zero exit for entry missing required field 'due'"
fi
rm -f /tmp/bidfilter-bad.json /tmp/bidfilter-nodue.json
echo "test 10 OK"

echo "== test 11: minimal JSON (only required fields) is accepted =="
printf '[{"id": "m1", "title": "Minimal", "agency": "State Transport Dept", "due": "2026-12-09T10:00:00-06:00"}]' > /tmp/bidfilter-min.json
./bidfilter --as-of 2026-12-06 --data /tmp/bidfilter-min.json 2>/dev/null > /tmp/bidfilter-t11.json
cat > /tmp/bidfilter-t11.expected <<'EOF'
[
  {
    "id": "m1",
    "title": "Minimal",
    "agency": "State Transport Dept",
    "due_date": "2026-12-09",
    "amount": null,
    "days_until": 3,
    "category": ""
  }
]
EOF
diff /tmp/bidfilter-t11.expected /tmp/bidfilter-t11.json || fail "test 11 output mismatch"
rm -f /tmp/bidfilter-min.json /tmp/bidfilter-banner.txt /tmp/bidfilter-t*.json /tmp/bidfilter-t*.expected
echo "test 11 OK"

echo "ALL TESTS PASSED"
