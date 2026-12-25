#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# Crux2 - the ordered view's shorter lock (one of the GPU tuner's ways, PS5GpuTuner) on the PC.
#
#   ps5/tests/rov/run-rov-tests.sh <work folder>
#
# Compiles vendor/pcsx2's tfx.glsl for 16 kinds of ordered view draw, each with the lock first (upstream's order)
# and with the source colour first, and draws the same overlapping triangles with both on a software Vulkan driver
# (Mesa's lavapipe): every pixel of the colour and the depth must be the same. It shows that the two orders work out
# the same picture; how the console's GPU keeps overlapping pixels in order, and the speed, only a console shows.
# Where Mesa's RADV is installed, "rov_test asm" and count_lock.py count the work inside the lock (see rov_test.cpp).
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
vendor=$(cd "$here/../../.." && pwd)/vendor/pcsx2
work=${1:?usage: run-rov-tests.sh <work folder>}
mkdir -p "$work"
icd=/usr/share/vulkan/icd.d/lvp_icd.json
loader=$(ls /usr/lib/x86_64-linux-gnu/libvulkan.so* 2> /dev/null | head -1 || true)
if [[ ! -f $vendor/bin/resources/shaders/vulkan/tfx.glsl || ! -f $icd || -z $loader ]] ||
    ! command -v glslangValidator > /dev/null || ! command -v spirv-val > /dev/null; then
    echo "ordered view lock: NOT RUN (needs vendor/pcsx2, glslangValidator, spirv-val, libvulkan and lavapipe, $icd)"
    exit 0
fi
python3 -I "$here/make_shaders.py" "$work" "$vendor/bin/resources/shaders/vulkan/tfx.glsl"
glslangValidator -V --target-env vulkan1.1 "$here/triangles.vert" -o "$work/triangles.vert.spv" > /dev/null
"${CXX:-c++}" -std=c++20 -O1 -w -I "$vendor/3rdparty/vulkan/include" "$here/rov_test.cpp" -o "$work/rov_test" "$loader"
mapfile -t cases < "$work/names"
if VK_ICD_FILENAMES=$icd VK_DRIVER_FILES=$icd "$work/rov_test" "$work" render "${cases[@]}"; then
    echo "ordered view lock: both orders draw the same picture"
else
    echo "ordered view lock: FAILED"
    exit 1
fi
