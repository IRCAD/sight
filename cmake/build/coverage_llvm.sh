#!/bin/sh

# cspell: ignore covmap etree lcov profdata
set -eu

profiles=$1
profdata=$2
llvm_cov=$3
lcov_cobertura=$4
objdump=$5
bin_dir=$6
lib_dir=$7
source_dir=$8

work_dir="$PWD/coverage-llvm"
report_dir="$PWD/coverage"
mkdir -p "$work_dir" "$report_dir"
merged_profile="$work_dir/merged.profdata"
"$profdata" merge --sparse --output="$merged_profile" "$profiles"

# Keep untested libraries in the report so their uncovered lines are visible.
set --
for binary in "$bin_dir"/* "$lib_dir"/*; do
    if [ -f "$binary" ] && [ ! -L "$binary" ] \
        && "$objdump" -h "$binary" 2>/dev/null | grep -q '[[:space:]]__llvm_covmap[[:space:]]'; then
        set -- "$@" "--object=$binary"
    fi
done
if [ "$#" -eq 0 ]; then
    echo "No Clang coverage mappings found in $bin_dir or $lib_dir." >&2
    exit 1
fi

# Read LLVM's file list to keep the same source scope as the GCC report.
"$llvm_cov" export --format=lcov --summary-only --instr-profile="$merged_profile" "$@" > "$work_dir/summary.lcov"
awk -v root="$source_dir/" '
    index($0, "SF:" root) == 1 {
        path = substr($0, length(root) + 4)
        if (path ~ /^(lib|module)\// && path !~ /test/) print substr($0, 4)
    }
' "$work_dir/summary.lcov" > "$work_dir/sources.txt"
if [ ! -s "$work_dir/sources.txt" ]; then
    echo "No Clang coverage found for production sources in $source_dir." >&2
    exit 1
fi

set -- "$@" --sources
while IFS= read -r source; do
    set -- "$@" "$source"
done < "$work_dir/sources.txt"

"$llvm_cov" export --format=lcov --instr-profile="$merged_profile" "$@" > "$work_dir/coverage.lcov"
"$lcov_cobertura" "$work_dir/coverage.lcov" --base-dir "$source_dir" --output "$report_dir/cobertura-coverage.xml"
"$llvm_cov" show --format=html --output-dir="$report_dir" --instr-profile="$merged_profile" "$@"

python3 - "$report_dir/cobertura-coverage.xml" <<'PY'
import sys
import xml.etree.ElementTree as ET

coverage = ET.parse(sys.argv[1]).getroot()
covered = int(coverage.attrib["lines-covered"])
total = int(coverage.attrib["lines-valid"])
hundredths = 10000 * covered // total
print(f"lines: {hundredths // 100}.{hundredths % 100:02d}%")
PY
