import argparse
import csv
import os
import shutil
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_PARTITIONS = os.path.join(REPO_ROOT, "partitions_xiao_8mb.csv")
DEFAULT_DATA_DIR = os.path.join(REPO_ROOT, "data")
DEFAULT_OUTPUT = os.path.join(REPO_ROOT, "littlefs.bin")
DEFAULT_BLOCK_SIZE = 4096
DEFAULT_PAGE_SIZE = 256


def parse_args():
    parser = argparse.ArgumentParser(description="Build littlefs.bin from repository data/ assets.")
    parser.add_argument("--tool", help="Path to the mklittlefs executable. Defaults to $MKLITTLEFS or mklittlefs on PATH.")
    parser.add_argument("--partitions", default=DEFAULT_PARTITIONS, help="Partition CSV to read the LittleFS size from.")
    parser.add_argument("--data-dir", default=DEFAULT_DATA_DIR, help="Directory containing LittleFS-ready assets.")
    parser.add_argument("--output", default=DEFAULT_OUTPUT, help="Output littlefs.bin path.")
    parser.add_argument("--block-size", type=int, default=DEFAULT_BLOCK_SIZE, help="LittleFS block size in bytes.")
    parser.add_argument("--page-size", type=int, default=DEFAULT_PAGE_SIZE, help="LittleFS page size in bytes.")
    parser.add_argument("--skip-minify", action="store_true", help="Skip refreshing data/ from www/ before building.")
    return parser.parse_args()


def find_mklittlefs(explicit_tool):
    if explicit_tool:
        return explicit_tool
    env_tool = os.environ.get("MKLITTLEFS")
    if env_tool:
        return env_tool
    return shutil.which("mklittlefs")


def read_partition_size(partitions_path):
    with open(partitions_path, newline="", encoding="utf-8") as handle:
        reader = csv.reader(line for line in handle if line.strip() and not line.lstrip().startswith("#"))
        for row in reader:
            if len(row) < 5:
                continue
            part_type = row[1].strip().lower()
            subtype = row[2].strip().lower()
            if part_type == "data" and subtype in {"spiffs", "littlefs"}:
                return int(row[4].strip(), 0)
    raise RuntimeError(f"No LittleFS/SPIFFS data partition found in {partitions_path}")


def run_minify():
    subprocess.run([sys.executable, os.path.join(REPO_ROOT, "scripts", "minify.py")], check=True, cwd=REPO_ROOT)


def build_image(tool_path, data_dir, output_path, partition_size, block_size, page_size):
    os.makedirs(os.path.dirname(output_path) or ".", exist_ok=True)
    subprocess.run(
        [
            tool_path,
            "-c", data_dir,
            "-p", str(page_size),
            "-b", str(block_size),
            "-s", str(partition_size),
            output_path,
        ],
        check=True,
        cwd=REPO_ROOT,
    )


def verify_image(tool_path, output_path, expected_size):
    actual_size = os.path.getsize(output_path)
    if actual_size != expected_size:
        raise RuntimeError(f"Built image size {actual_size} does not match partition size {expected_size}")

    result = subprocess.run(
        [tool_path, "-l", output_path],
        check=True,
        capture_output=True,
        text=True,
        cwd=REPO_ROOT,
    )
    print(result.stdout.strip())


def main():
    args = parse_args()
    tool_path = find_mklittlefs(args.tool)
    if not tool_path:
        raise SystemExit(
            "mklittlefs not found. Install it via the Arduino LittleFS upload plugin, PlatformIO, "
            "or set --tool /path/to/mklittlefs."
        )

    if not args.skip_minify:
        run_minify()

    partition_size = read_partition_size(args.partitions)
    build_image(tool_path, args.data_dir, args.output, partition_size, args.block_size, args.page_size)
    verify_image(tool_path, args.output, partition_size)
    print(f"Built {args.output} ({partition_size} bytes)")


if __name__ == "__main__":
    main()
