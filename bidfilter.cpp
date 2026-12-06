// bidfilter - bid deadline filter with JSON output
// Copyright (c) 2026 Copper Consulting Agency, Baton Rouge, LA.
//
// A C++17 command-line tool for the real bidding workflow of Copper
// Consulting Agency. It reads bids and prints the matching bids as a
// JSON array on stdout, using only the C++ standard library (no
// external dependencies, no network) — ready to pipe into other tools.
//
// Two data modes (business tool first, portfolio piece second):
//   --data <bids.json>  LIVE DATA: reads the synced bids file in the
//                       ops JSON shape (a flat array of objects with
//                       id, title, agency, due (RFC3339), kind,
//                       status and optional notes/file/priority).
//                       This is how live bids from the procurement
//                       portals are used: LaPAC listings are public
//                       and flow into the synced file; BidNet Direct,
//                       BidExpress and Source Louisiana / SupplierOne
//                       are login-gated, so their bids reach the tool
//                       only as rows imported into that file. The tool
//                       never logs in to a portal and never fetches
//                       anything over the network.
//   (no --data)         SAMPLE DATA: the bundled bids.csv is used.
//                       It is fictional sample data, clearly labeled
//                       as such, for offline demo and testing only.
//   The active mode and entry count are printed on stderr, so stdout
//   stays pure JSON.
//
// CSV format (header row required):
//   id,title,agency,due_date,amount,category
//   due_date is YYYY-MM-DD; amount is a plain number (USD).
//   Fields may be double-quoted; quoted fields may contain commas.
//
// Usage:
//   bidfilter [options] [--data bids.json | csv-file]
//     --days N       only include bids due within N days (0 = due today)
//     --keyword STR  only include bids whose title, agency or category
//                    contains STR (case-insensitive)
//     --as-of DATE   reference date YYYY-MM-DD (default: today)
//     --data FILE    read live bids from a JSON file in the ops shape
//     --help         print usage
//   csv-file defaults to "bids.csv" in the current directory.
//
// Output: a JSON array of objects, one per matching bid, in file order:
//   [{"id": "...", "title": "...", "agency": "...", "due_date": "...",
//     "amount": 45000.00, "days_until": 3, "category": "..."}]
// In live (--data) mode there is no amount in the source file, so
// "amount" is null and each object also carries "status" (the ops
// status, e.g. "target"); "category" holds the ops kind.
//
// The tool never submits a bid anywhere.
//
// Exit status: 0 on success, 1 on usage / file / data errors.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

// Parse "YYYY-MM-DD" into a time_t at noon local time (noon avoids
// daylight-saving boundary problems when differencing whole days).
bool parseDate(const std::string& s, std::time_t& out) {
    int y = 0, m = 0, d = 0;
    char dash1 = 0, dash2 = 0;
    std::istringstream in(s);
    if (!(in >> y >> dash1 >> m >> dash2 >> d) || dash1 != '-' ||
        dash2 != '-' || !in.eof()) {
        return false;
    }
    if (y < 1900 || m < 1 || m > 12 || d < 1 || d > 31) return false;
    std::tm tmv{};
    tmv.tm_year = y - 1900;
    tmv.tm_mon = m - 1;
    tmv.tm_mday = d;
    tmv.tm_hour = 12;
    tmv.tm_isdst = -1;
    out = std::mktime(&tmv);
    return out != static_cast<std::time_t>(-1);
}

// Whole days from `from` to `to` (negative if `to` is in the past).
long daysBetween(std::time_t from, std::time_t to) {
    double diff = std::difftime(to, from);
    long days = static_cast<long>(diff / 86400.0);
    if (diff >= 0 && diff - static_cast<double>(days) * 86400.0 >= 43200.0)
        ++days;
    else if (diff < 0 && static_cast<double>(days) * 86400.0 - diff >= 43200.0)
        --days;
    return days;
}

std::string trim(const std::string& s) {
    std::size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    std::size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

// Split one CSV record into fields, honouring double-quoted fields
// ("" inside a quoted field is a literal quote).
std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
        std::string field;
        if (i < line.size() && line[i] == '"') {
            ++i;  // opening quote
            while (i < line.size()) {
                if (line[i] == '"') {
                    if (i + 1 < line.size() && line[i + 1] == '"') {
                        field += '"';
                        i += 2;
                    } else {
                        ++i;  // closing quote
                        break;
                    }
                } else {
                    field += line[i++];
                }
            }
            while (i < line.size() && line[i] != ',') ++i;
        } else {
            while (i < line.size() && line[i] != ',' && line[i] != '\r' &&
                   line[i] != '\n') {
                field += line[i++];
            }
        }
        fields.push_back(trim(field));
        if (i < line.size() && line[i] == ',') ++i;
        if (i < line.size() && (line[i] == '\r' || line[i] == '\n')) break;
    }
    return fields;
}

std::string toLower(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

bool containsCi(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    return toLower(haystack).find(toLower(needle)) != std::string::npos;
}

// Escape a string for inclusion in JSON.
std::string jsonEscape(const std::string& s) {
    std::ostringstream out;
    for (char c : s) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    out << "\\u" << std::hex << std::setw(4)
                        << std::setfill('0')
                        << static_cast<int>(static_cast<unsigned char>(c))
                        << std::dec << std::setfill(' ');
                } else {
                    out << c;
                }
        }
    }
    return out.str();
}

// One bid entry from either the CSV or the JSON file.
struct Bid {
    std::string id;
    std::string title;
    std::string agency;
    std::string dueDate;  // YYYY-MM-DD
    double amount = 0.0;  // CSV only; hasAmount == false for JSON entries
    bool hasAmount = false;
    std::string category;  // CSV category, or JSON kind
    std::string status;    // JSON only; empty for CSV entries
    long daysUntil = 0;
};

void usage(const char* prog) {
    std::cerr
        << "Usage: " << prog
        << " [--days N] [--keyword STR] [--as-of YYYY-MM-DD] [--data FILE] [csv-file]\n"
        << "  --days N       include only bids due within N days of the reference date\n"
        << "  --keyword STR  include only bids matching STR in title, agency or category\n"
        << "  --as-of DATE   reference date (default: today)\n"
        << "  --data FILE    read LIVE bids from a JSON file in the ops shape\n"
        << "                 (flat array of {id,title,agency,due,kind,status,...});\n"
        << "                 without it, the bundled sample CSV is used instead\n"
        << "  csv-file       bids CSV to read (default: bids.csv)\n";
}

// ------------------------------------------------------------------
// CSV loader (bundled sample data, or any CSV of the same shape).
// Returns false (with an error on stderr) on failure.
// ------------------------------------------------------------------
bool loadCsv(const std::string& path, std::vector<Bid>& out) {
    std::ifstream in(path);
    if (!in) {
        std::cerr << "bidfilter: cannot open '" << path << "'\n";
        return false;
    }

    // Header row (skip leading '#' comment lines).
    std::string line;
    do {
        if (!std::getline(in, line)) {
            std::cerr << "bidfilter: '" << path << "' is empty\n";
            return false;
        }
    } while (!line.empty() && line[0] == '#');

    int lineno = 1;
    while (std::getline(in, line)) {
        ++lineno;
        if (trim(line).empty() || line[0] == '#') continue;
        std::vector<std::string> f = splitCsv(line);
        if (f.size() < 6) {
            std::cerr << "bidfilter: line " << lineno << ": expected 6 fields, got "
                      << f.size() << "\n";
            return false;
        }
        Bid bid;
        bid.id = f[0];
        bid.title = f[1];
        bid.agency = f[2];
        bid.dueDate = f[3];
        bid.category = f[5];
        std::time_t due = 0;
        if (!parseDate(f[3], due)) {
            std::cerr << "bidfilter: line " << lineno << ": bad due date '" << f[3]
                      << "'\n";
            return false;
        }
        try {
            std::size_t used = 0;
            bid.amount = std::stod(f[4], &used);
            if (used != f[4].size()) throw std::invalid_argument("trailing");
        } catch (const std::exception&) {
            std::cerr << "bidfilter: line " << lineno << ": bad amount '" << f[4]
                      << "'\n";
            return false;
        }
        bid.hasAmount = true;
        out.push_back(bid);
    }
    return true;
}

// ------------------------------------------------------------------
// Minimal JSON reader for the ops bids file.
//
// The ops file is a flat array of objects with known string fields
// (id, title, agency, due, kind, status, notes, file) and one
// optional boolean (priority). Unknown fields are skipped; missing
// optional fields are tolerated; a missing required field or any
// malformed JSON fails with a clear error. Standard library only.
// ------------------------------------------------------------------
class JsonReader {
  public:
    JsonReader(const std::string& text, const std::string& path)
        : text_(text), path_(path) {}

    // Parse the top-level array of bid objects into `out`.
    // Returns false (with an error on stderr) on failure.
    bool parseBids(std::vector<Bid>& out) {
        skipWs();
        if (!consume('[')) return fail("expected a JSON array of bids");
        skipWs();
        if (consume(']')) {
            skipWs();
            if (pos_ != text_.size())
                return fail("trailing data after JSON array");
            return true;
        }
        std::size_t index = 0;
        for (;;) {
            skipWs();
            Bid bid;
            if (!parseBid(bid, index)) return false;
            out.push_back(bid);
            ++index;
            skipWs();
            if (consume(',')) continue;
            if (consume(']')) break;
            return fail("expected ',' or ']' after entry " +
                        std::to_string(index - 1));
        }
        skipWs();
        if (pos_ != text_.size())
            return fail("trailing data after JSON array");
        return true;
    }

  private:
    const std::string& text_;
    const std::string& path_;
    std::size_t pos_ = 0;

    bool fail(const std::string& msg) {
        std::cerr << "bidfilter: '" << path_ << "': " << msg << "\n";
        return false;
    }

    void skipWs() {
        while (pos_ < text_.size() &&
               (text_[pos_] == ' ' || text_[pos_] == '\t' ||
                text_[pos_] == '\n' || text_[pos_] == '\r'))
            ++pos_;
    }

    bool consume(char c) {
        if (pos_ < text_.size() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool consumeLiteral(const char* lit) {
        std::size_t n = std::strlen(lit);
        if (text_.compare(pos_, n, lit) == 0) {
            pos_ += n;
            return true;
        }
        return false;
    }

    static void appendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    bool parseHex4(unsigned& out) {
        if (pos_ + 4 > text_.size()) return false;
        unsigned v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = text_[pos_ + static_cast<std::size_t>(i)];
            v <<= 4;
            if (c >= '0' && c <= '9')
                v |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f')
                v |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                v |= static_cast<unsigned>(c - 'A' + 10);
            else
                return false;
        }
        pos_ += 4;
        out = v;
        return true;
    }

    // Parse a JSON string (pos_ at the opening quote). Handles all
    // escapes, including \uXXXX and surrogate pairs.
    bool parseString(std::string& out) {
        if (pos_ >= text_.size() || text_[pos_] != '"')
            return fail("expected a string");
        ++pos_;
        out.clear();
        for (;;) {
            if (pos_ >= text_.size())
                return fail("unterminated string");
            unsigned char c = static_cast<unsigned char>(text_[pos_]);
            if (c == '"') {
                ++pos_;
                return true;
            }
            if (c == '\\') {
                ++pos_;
                if (pos_ >= text_.size())
                    return fail("unterminated escape in string");
                char esc = text_[pos_++];
                switch (esc) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        unsigned cp = 0;
                        if (!parseHex4(cp))
                            return fail("bad \\u escape");
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            unsigned lo = 0;
                            if (pos_ + 1 >= text_.size() ||
                                text_[pos_] != '\\' || text_[pos_ + 1] != 'u')
                                return fail("unpaired high surrogate in \\u escape");
                            pos_ += 2;
                            if (!parseHex4(lo) || lo < 0xDC00 || lo > 0xDFFF)
                                return fail("bad low surrogate in \\u escape");
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                            return fail("unpaired low surrogate in \\u escape");
                        }
                        appendUtf8(out, cp);
                        break;
                    }
                    default:
                        return fail(std::string("bad escape '\\") + esc + "'");
                }
                continue;
            }
            if (c < 0x20)
                return fail("unescaped control character in string");
            out += static_cast<char>(c);
            ++pos_;
        }
    }

    // Skip any JSON value (string, number, true/false/null, object, array).
    bool skipValue() {
        skipWs();
        if (pos_ >= text_.size()) return fail("malformed value");
        char c = text_[pos_];
        if (c == '"') {
            std::string s;
            return parseString(s);
        }
        if (c == '{') {
            ++pos_;
            skipWs();
            if (consume('}')) return true;
            for (;;) {
                std::string key;
                skipWs();
                if (!parseString(key)) return false;
                skipWs();
                if (!consume(':')) return fail("expected ':' after object key");
                if (!skipValue()) return false;
                skipWs();
                if (consume(',')) continue;
                if (consume('}')) return true;
                return fail("expected ',' or '}' in object");
            }
        }
        if (c == '[') {
            ++pos_;
            skipWs();
            if (consume(']')) return true;
            for (;;) {
                if (!skipValue()) return false;
                skipWs();
                if (consume(',')) continue;
                if (consume(']')) return true;
                return fail("expected ',' or ']' in array");
            }
        }
        if (consumeLiteral("true") || consumeLiteral("false") ||
            consumeLiteral("null"))
            return true;
        // Number: [-]digits[.digits][eE[+-]digits]
        std::size_t start = pos_;
        if (pos_ < text_.size() && text_[pos_] == '-') ++pos_;
        if (pos_ >= text_.size() ||
            !std::isdigit(static_cast<unsigned char>(text_[pos_])))
            return fail("malformed value");
        while (pos_ < text_.size() &&
               std::isdigit(static_cast<unsigned char>(text_[pos_])))
            ++pos_;
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            if (pos_ >= text_.size() ||
                !std::isdigit(static_cast<unsigned char>(text_[pos_])))
                return fail("malformed number");
            while (pos_ < text_.size() &&
                   std::isdigit(static_cast<unsigned char>(text_[pos_])))
                ++pos_;
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < text_.size() &&
                (text_[pos_] == '+' || text_[pos_] == '-'))
                ++pos_;
            if (pos_ >= text_.size() ||
                !std::isdigit(static_cast<unsigned char>(text_[pos_])))
                return fail("malformed number");
            while (pos_ < text_.size() &&
                   std::isdigit(static_cast<unsigned char>(text_[pos_])))
                ++pos_;
        }
        (void)start;
        return true;
    }

    // Parse one bid object (pos_ at '{'). Required: id, title, agency,
    // due. Optional: kind, status, notes, file, priority. Unknown
    // fields are skipped. `index` is the 0-based entry number.
    bool parseBid(Bid& bid, std::size_t index) {
        std::string idx = std::to_string(index);
        if (!consume('{'))
            return fail("entry " + idx + ": expected '{'");
        skipWs();
        if (consume('}'))
            return fail("entry " + idx +
                        ": empty object, missing required fields "
                        "id/title/agency/due");
        bool haveId = false, haveTitle = false, haveAgency = false,
             haveDue = false;
        for (;;) {
            std::string key;
            skipWs();
            if (!parseString(key)) return false;
            skipWs();
            if (!consume(':'))
                return fail("entry " + idx + ": expected ':' after key");
            skipWs();
            if (key == "id" || key == "title" || key == "agency" ||
                key == "due" || key == "kind" || key == "status" ||
                key == "notes" || key == "file") {
                if (pos_ >= text_.size() || text_[pos_] != '"')
                    return fail("entry " + idx + ": field \"" + key +
                                "\" must be a string");
                std::string val;
                if (!parseString(val)) return false;
                if (key == "id") { bid.id = val; haveId = true; }
                else if (key == "title") { bid.title = val; haveTitle = true; }
                else if (key == "agency") { bid.agency = val; haveAgency = true; }
                else if (key == "due") { bid.dueDate = val; haveDue = true; }
                else if (key == "kind") { bid.category = val; }
                else if (key == "status") { bid.status = val; }
                // notes / file are read and discarded.
            } else {
                // Unknown field (incl. the optional boolean "priority"):
                // skip its value.
                if (!skipValue()) return false;
            }
            skipWs();
            if (consume(',')) continue;
            if (consume('}')) break;
            return fail("entry " + idx + ": expected ',' or '}' in object");
        }
        if (!haveId)
            return fail("entry " + idx + ": missing required field \"id\"");
        if (!haveTitle)
            return fail("entry " + idx + ": missing required field \"title\"");
        if (!haveAgency)
            return fail("entry " + idx + ": missing required field \"agency\"");
        if (!haveDue)
            return fail("entry " + idx + ": missing required field \"due\"");
        // due is RFC3339 ("2026-12-09T10:00:00-06:00"); keep the date part.
        if (bid.dueDate.size() < 10 || bid.dueDate[4] != '-' ||
            bid.dueDate[7] != '-') {
            return fail("entry " + idx + ": bad due date '" + bid.dueDate +
                        "' (want RFC3339)");
        }
        std::string datePart = bid.dueDate.substr(0, 10);
        std::time_t due = 0;
        if (!parseDate(datePart, due)) {
            return fail("entry " + idx + ": bad due date '" + bid.dueDate + "'");
        }
        bid.dueDate = datePart;
        bid.hasAmount = false;
        bid.amount = 0.0;
        return true;
    }
};

bool loadJson(const std::string& path, std::vector<Bid>& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::cerr << "bidfilter: cannot open '" << path << "'\n";
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    if (in.bad()) {
        std::cerr << "bidfilter: cannot read '" << path << "'\n";
        return false;
    }
    std::string text = ss.str();
    JsonReader reader(text, path);
    return reader.parseBids(out);
}

}  // namespace

int main(int argc, char** argv) {
    std::string csvPath = "bids.csv";
    std::string dataPath;
    std::string keyword;
    std::string asOf;
    long maxDays = -1;  // -1 = no deadline filter
    bool haveKeyword = false;
    bool haveData = false;
    bool csvGiven = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            usage(argv[0]);
            return 0;
        } else if (arg == "--days") {
            if (++i >= argc) {
                std::cerr << "bidfilter: --days needs a number\n";
                return 1;
            }
            char* end = nullptr;
            maxDays = std::strtol(argv[i], &end, 10);
            if (end == argv[i] || *end != '\0' || maxDays < 0) {
                std::cerr << "bidfilter: --days needs a non-negative integer\n";
                return 1;
            }
        } else if (arg == "--keyword") {
            if (++i >= argc) {
                std::cerr << "bidfilter: --keyword needs a string\n";
                return 1;
            }
            keyword = argv[i];
            haveKeyword = true;
        } else if (arg == "--as-of") {
            if (++i >= argc) {
                std::cerr << "bidfilter: --as-of needs a YYYY-MM-DD date\n";
                return 1;
            }
            asOf = argv[i];
        } else if (arg == "--data") {
            if (++i >= argc) {
                std::cerr << "bidfilter: --data needs a path to a bids JSON file\n";
                return 1;
            }
            dataPath = argv[i];
            haveData = true;
        } else if (arg.rfind("--data=", 0) == 0) {
            dataPath = arg.substr(7);
            if (dataPath.empty()) {
                std::cerr << "bidfilter: --data needs a path to a bids JSON file\n";
                return 1;
            }
            haveData = true;
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "bidfilter: unknown option '" << arg << "'\n";
            usage(argv[0]);
            return 1;
        } else {
            csvPath = arg;
            csvGiven = true;
        }
    }

    if (haveData && csvGiven) {
        std::cerr << "bidfilter: cannot combine --data with a CSV file argument\n";
        return 1;
    }

    std::time_t refTime = 0;
    if (!asOf.empty()) {
        if (!parseDate(asOf, refTime)) {
            std::cerr << "bidfilter: bad --as-of date '" << asOf
                      << "' (use YYYY-MM-DD)\n";
            return 1;
        }
    } else {
        std::time_t now = std::time(nullptr);
        std::tm today{};
        if (now == static_cast<std::time_t>(-1) ||
            localtime_r(&now, &today) == nullptr) {
            std::cerr << "bidfilter: cannot read current time\n";
            return 1;
        }
        today.tm_hour = 12;
        today.tm_min = 0;
        today.tm_sec = 0;
        refTime = std::mktime(&today);
    }

    std::vector<Bid> bids;
    if (haveData) {
        if (!loadJson(dataPath, bids)) return 1;
        std::cerr << "LIVE DATA: " << bids.size() << " entries from "
                  << dataPath << "\n";
    } else {
        if (!loadCsv(csvPath, bids)) return 1;
        if (!csvGiven || csvPath == "bids.csv")
            std::cerr << "SAMPLE DATA: " << bids.size() << " entries from "
                      << csvPath << " (bundled sample CSV — not live bids)\n";
        else
            std::cerr << "CSV DATA: " << bids.size() << " entries from "
                      << csvPath << "\n";
    }

    std::vector<Bid> matches;
    for (auto& bid : bids) {
        std::time_t due = 0;
        if (!parseDate(bid.dueDate, due)) {
            std::cerr << "bidfilter: bad due date '" << bid.dueDate << "'\n";
            return 1;
        }
        bid.daysUntil = daysBetween(refTime, due);
        if (maxDays >= 0 && (bid.daysUntil < 0 || bid.daysUntil > maxDays))
            continue;
        if (haveKeyword && !containsCi(bid.title, keyword) &&
            !containsCi(bid.agency, keyword) &&
            !containsCi(bid.category, keyword))
            continue;
        matches.push_back(bid);
    }

    std::cout << "[\n";
    for (std::size_t i = 0; i < matches.size(); ++i) {
        const Bid& b = matches[i];
        std::cout << "  {\n"
                  << "    \"id\": \"" << jsonEscape(b.id) << "\",\n"
                  << "    \"title\": \"" << jsonEscape(b.title) << "\",\n"
                  << "    \"agency\": \"" << jsonEscape(b.agency) << "\",\n"
                  << "    \"due_date\": \"" << jsonEscape(b.dueDate) << "\",\n";
        if (b.hasAmount) {
            std::cout << "    \"amount\": " << std::fixed << std::setprecision(2)
                      << b.amount << ",\n";
        } else {
            std::cout << "    \"amount\": null,\n";
        }
        std::cout << "    \"days_until\": " << b.daysUntil << ",\n"
                  << "    \"category\": \"" << jsonEscape(b.category) << "\"";
        if (!b.status.empty()) {
            std::cout << ",\n    \"status\": \"" << jsonEscape(b.status) << "\"";
        }
        std::cout << "\n  }" << (i + 1 < matches.size() ? "," : "") << "\n";
    }
    std::cout << "]\n";
    return 0;
}
