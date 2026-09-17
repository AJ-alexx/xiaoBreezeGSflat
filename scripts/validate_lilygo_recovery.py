import csv
import pathlib
import re
import sys


REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
INO_PATH = REPO_ROOT / "lilygo" / "tbeam_full_sx1262_868.ino"
PARTITIONS_PATH = REPO_ROOT / "lilygo" / "partitions_tbeam_4mb.csv"


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def read_partition():
    with PARTITIONS_PATH.open(encoding="utf-8", newline="") as handle:
        reader = csv.reader(
            line for line in handle if line.strip() and not line.lstrip().startswith("#")
        )
        for row in reader:
            if len(row) < 5:
                continue
            if row[1].strip().lower() != "data":
                continue
            if row[2].strip().lower() not in {"spiffs", "littlefs"}:
                continue
            return int(row[3].strip(), 0), int(row[4].strip(), 0)
    raise SystemExit("No LilyGO LittleFS/SPIFFS partition found")


def require_regex(text, pattern, message):
    require(re.search(pattern, text, re.MULTILINE | re.DOTALL), message)


def main():
    source = INO_PATH.read_text(encoding="utf-8")
    expected_offset, expected_size = read_partition()

    offset_match = re.search(r"EXPECTED_FS_OFFSET\s*=\s*(0x[0-9A-Fa-f]+|\d+);", source)
    size_match = re.search(r"EXPECTED_FS_SIZE\s*=\s*(0x[0-9A-Fa-f]+|\d+);", source)
    require(offset_match and size_match, "Missing LittleFS offset/size constants in LilyGO sketch")
    require(int(offset_match.group(1), 0) == expected_offset, "LilyGO FS offset does not match partition CSV")
    require(int(size_match.group(1), 0) == expected_size, "LilyGO FS size does not match partition CSV")

    required_tokens = [
        "LittleFS.begin(false)",
        "Breezedude Recovery",
        "Upload <strong>littlefs.bin</strong>",
        "new WebSocket",
        "Save WiFi and Reconnect STA",
        "filename.equalsIgnoreCase(\"littlefs.bin\")",
        "does not match LittleFS partition size",
        "expireStalePilots(millis())",
        "case FANET_TYPE_GROUND_TRACKING:",
        "case FANET_TYPE_HW_INFO:",
        "state_Walking",
    ]
    for token in required_tokens:
        require(token in source, f"Missing expected LilyGO recovery token: {token}")

    require_regex(
        source,
        r'server\.on\("/api/status"',
        "Missing /api/status route",
    )
    require_regex(
        source,
        r'server\.on\("/partition_status"',
        "Missing /partition_status route",
    )
    require_regex(
        source,
        r'server\.on\(\s*"/update"',
        "Missing /update route",
    )
    require_regex(
        source,
        r'server\.on\("/reboot"',
        "Missing /reboot route",
    )
    require_regex(
        source,
        r'server\.on\("/index\.html"',
        "Missing /index.html route",
    )
    require_regex(
        source,
        r'server\.on\("/index\.html\.gz"',
        "Missing /index.html.gz route",
    )
    require_regex(
        source,
        r"serveStatic\(\"/\", LittleFS, \"/\"\)\.setDefaultFile\(\"index\.html\"\)",
        "LittleFS static asset serving is not configured with index.html default",
    )

    print("LilyGO recovery validation passed")
    print(f"Partition offset: 0x{expected_offset:06X}")
    print(f"Partition size:   0x{expected_size:06X}")


if __name__ == "__main__":
    main()
