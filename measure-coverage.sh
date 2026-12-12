#!/bin/sh

set -eu
ROOT="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${ROOT}/build/coverage"
PROFILE_DIR="${BUILD_DIR}/profiles"
PROFILE="${BUILD_DIR}/tests.profdata"
: "${COVERAGE_CC:?Run this script in the Nix development shell, or set COVERAGE_CC and COVERAGE_CXX to clang.}"
: "${COVERAGE_CXX:?Set COVERAGE_CXX to clang++.}"

CC="${COVERAGE_CC}" CXX="${COVERAGE_CXX}" cmake -S "${ROOT}/tests" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Debug -DCOVERAGE=ON
cmake --build "${BUILD_DIR}"

rm -rf "${PROFILE_DIR}"
LLVM_PROFILE_FILE="${PROFILE_DIR}/%m-%p.profraw" ctest --test-dir "${BUILD_DIR}" --output-on-failure --no-tests=error --exclude-regex '^web$'
llvm-profdata merge -sparse -o "${PROFILE}" "${PROFILE_DIR}"/*.profraw

set --
for program in "${BUILD_DIR}"/test-*; do
    if [ -f "${program}" ] && [ -x "${program}" ]; then
        set -- "$@" -object "${program}"
    fi
done

# llvm-cov warns of mismatched data for each function that a test program compiles but never calls, and reads that function's coverage from the programs that call it.
llvm-cov report "$@" -instr-profile="${PROFILE}" -show-region-summary=false -show-branch-summary -sources "${ROOT}/include" "${ROOT}/src" "${ROOT}/tools"
llvm-cov show "$@" -instr-profile="${PROFILE}" -show-branches=count -format=html -output-dir="${BUILD_DIR}/html" -sources "${ROOT}/include" "${ROOT}/src" "${ROOT}/tools"
echo "Wrote ${BUILD_DIR}/html/index.html"

cd "${ROOT}/tools/web"
node --test --experimental-test-coverage --test-coverage-exclude='test/**'
