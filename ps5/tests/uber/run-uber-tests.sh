#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# Crux2 - ubershaders on the PC.
#
#   ps5/tests/uber/run-uber-tests.sh <work folder> [how many random draws] [seed]
#
# The general shader (tfx_uber.glsl) must give what a draw's own (tfx.glsl) gives. make_shaders.py checks that it
# was made from the tfx.glsl that is there, then writes every field's every value and random draws; uber_test.cpp
# draws each both ways on a software Vulkan driver (Mesa's lavapipe) and compares. Without
# vendor/pcsx2, glslangValidator, Vulkan's headers or the driver it says what is missing.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
vendor=$(cd "$here/../../.." && pwd)/vendor/pcsx2
work=${1:?usage: run-uber-tests.sh <work folder> [draws] [seed]}
draws=${2:-300}
seed=${3:-1}
mkdir -p "$work"
icd=/usr/share/vulkan/icd.d/lvp_icd.json
if [[ ! -f $vendor/bin/resources/shaders/vulkan/tfx_uber.glsl ]]; then
    echo "ubershaders: NOT RUN (needs vendor/pcsx2: ps5/tools/fetch-pcsx2.sh)"
    exit 0
fi
if ! command -v glslangValidator > /dev/null || ! command -v python3 > /dev/null || [[ ! -f /usr/include/vulkan/vulkan.h ]]; then
    echo "ubershaders: NOT RUN (needs glslangValidator, python3 and Vulkan's headers: libvulkan-dev)"
    exit 0
fi
python3 "$here/make_shaders.py" "$vendor" "$work" "$draws" "$seed"
glslangValidator -V --target-env vulkan1.1 -DIIP=0 "$here/uber.vert" -o "$work/flat.vert.spv" > /dev/null
glslangValidator -V --target-env vulkan1.1 -DIIP=1 "$here/uber.vert" -o "$work/smooth.vert.spv" > /dev/null
"${CXX:-c++}" -std=c++20 -O1 -g -Wall -Wextra -Wno-missing-field-initializers "$here/uber_test.cpp" -o "$work/uber_test" -lvulkan
if [[ ! -f $icd ]]; then
    echo "ubershaders: pictures NOT RUN (needs Mesa's lavapipe, $icd)"
    exit 0
fi
parts=$(nproc)
pids=()
for ((i = 0; i < parts; i++)); do
    LP_NUM_THREADS=1 VK_ICD_FILENAMES=$icd VK_DRIVER_FILES=$icd "$work/uber_test" "$work" "$i" "$parts" > "$work/part$i.txt" 2>&1 &
    pids+=($!)
done
status=0
for pid in "${pids[@]}"; do wait "$pid" || status=1; done
for ((i = 0; i < parts; i++)); do cat "$work/part$i.txt"; done
exit $status
