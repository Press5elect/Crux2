#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# Crux2 - ubershaders on the PC: random draws' own pixel shaders (tfx.glsl) and the general one
# (tfx_uber.glsl) in each of its kinds, for uber_test.cpp.
#
#   make_shaders.py <vendor/pcsx2> <work folder> <how many> <seed>
#
# Checks first that nothing was forgotten: tfx_uber.glsl made from the pixel shader that is there, and every
# macro GetTFXFragmentShader writes known to GSDeviceVK_Uber.cpp.
import concurrent.futures, hashlib, os, random, re, shutil, subprocess, sys

OPT = shutil.which("spirv-opt")

vendor, work, count, seed = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
vulkan = vendor + "/pcsx2/GS/Renderers/Vulkan"
shaders = vendor + "/bin/resources/shaders/vulkan"
tfx = open(shaders + "/tfx.glsl").read()
uber = open(shaders + "/tfx_uber.glsl").read()

# The pixel shader tfx_uber.glsl was made from. After a change to tfx.glsl: make it in tfx_uber.glsl too, run this
# test, and write the new sum here.
MADE_FROM = "99667276381b128322ddea995bdaf0b6ac997424b0954f32356e6a6239b319fe"
now = hashlib.sha256(tfx[tfx.index("#ifdef FRAGMENT_SHADER"):].encode()).hexdigest()
if now != MADE_FROM:
    sys.exit(f"tfx.glsl's pixel shader has changed ({now}): make the change in tfx_uber.glsl too (make_shaders.py)")

written = set(re.findall(r'AddMacro\(ss, "(PS_\w+)", (?:static_cast<u32>\()?sel\.', open(vulkan + "/GSDeviceVK.cpp").read()))
known = set(re.findall(r'FIELD\("(PS_\w+)"', open(vulkan + "/GSDeviceVK_Uber.cpp").read()))
compiled_in = {"PS_IIP", "PS_ROV_COLOR", "PS_ROV_DEPTH", "PS_ROV_LATE_LOCK"}
if written != known | compiled_in:
    sys.exit(f"the selector's fields differ: {sorted(written ^ (known | compiled_in))}")

# How many values each field has.
VALUES = {"PS_WMS": 4, "PS_WMT": 4, "PS_AEM_FMT": 3, "PS_PAL_FMT": 4, "PS_DST_FMT": 3, "PS_DEPTH_FMT": 4, "PS_CHANNEL_FETCH": 7,
    "PS_TFX": 5, "PS_ATST": 5, "PS_AFAIL": 6, "PS_BLEND_HW": 7, "PS_BLEND_A": 3, "PS_BLEND_B": 3, "PS_BLEND_C": 3, "PS_BLEND_D": 3,
    "PS_BLEND_MIX": 3, "PS_PROCESS_BA": 4, "PS_PROCESS_RG": 4, "PS_DITHER": 4, "PS_SCANMSK": 4, "PS_ZTST": 4, "PS_AA1": 4,
    "PS_ANISOTROPIC_FILTERING": [0, 2, 4, 8, 16], "PS_DATE": [0, 5, 6], "PS_ROV_DEPTH": 3}
# Rare in games and hiding everything else when they are on.
RARE = {"PS_CHANNEL_FETCH", "PS_URBAN_CHAOS_HLE", "PS_TALES_OF_ABYSS_HLE", "PS_SHUFFLE", "PS_NO_COLOR", "PS_SCANMSK", "PS_DATE",
    "PS_TEX_IS_FB", "PS_ANISOTROPIC_FILTERING", "PS_DEPTH_FMT", "PS_COLCLIP_HW"}
names = sorted(written)
rng = random.Random(seed)


def selector(number):
    often = rng.choice([0.15, 0.35, 0.6])
    s = {}
    for name in names:
        values = VALUES.get(name, 2)
        values = list(range(values)) if isinstance(values, int) else values
        s[name] = rng.choice(values[1:]) if rng.random() < (0.08 if name in RARE else often) else 0
    if rng.random() < 0.9:
        s["PS_TFX"] = rng.randrange(5)
    if number % 3 != 0:
        s["PS_ROV_COLOR"] = s["PS_ROV_DEPTH"] = 0
    # Each field alone first, every value of it.
    return s


def alone():
    for name in names:
        values = VALUES.get(name, 2)
        values = list(range(values)) if isinstance(values, int) else values
        for v in values:
            for base in ({}, {"PS_TFX": 0, "PS_TCC": 1, "PS_FST": 1, "PS_BLEND_A": 0, "PS_BLEND_B": 1, "PS_BLEND_C": 0, "PS_BLEND_D": 1,
                    "PS_ATST": 2, "PS_SHUFFLE": 0}, {"PS_SHUFFLE": 1, "PS_PROCESS_BA": 1, "PS_PROCESS_RG": 2, "PS_FBMASK": 1}):
                s = {n: 0 for n in names}
                s["PS_IIP"] = 1
                s.update(base)
                s[name] = v
                yield s


def kind(s):
    rt = (s["PS_TEX_IS_FB"] or s["PS_AFAIL"] in (2, 3, 5) or s["PS_FBMASK"] or s["PS_DATE"] >= 5 or
        ((s["PS_BLEND_A"] or s["PS_BLEND_B"] or s["PS_BLEND_D"]) and 1 in (s["PS_BLEND_A"], s["PS_BLEND_B"], s["PS_BLEND_C"], s["PS_BLEND_D"])) or
        (s["PS_BLEND_C"] == 1 and s["PS_A_MASKED"]))
    depth = s["PS_AFAIL"] in (1, 5) or s["PS_ZTST"] in (2, 3) or s["PS_AA1"] == 3
    gives = s["PS_ZCLAMP"] or s["PS_ZFLOOR"] or depth
    rc, rd = s["PS_ROV_COLOR"], s["PS_ROV_DEPTH"]
    k = {"IIP": s["PS_IIP"], "ZWRITE": int(bool(gives and not rd)), "RT_READ": int(bool(rt and not rc)), "DEPTH_READ": int(bool(depth and not rd)),
        "ROV_COLOR": rc, "ROV_DEPTH": rd, "EARLY": int(bool(rc and not rd and not gives))}
    return None if (rc or rd) and (k["RT_READ"] or k["DEPTH_READ"]) else k


# The fields side by side, five bits each: where they are is GSDeviceVK_Uber.cpp's own business.
fields = [n for n in names if n not in compiled_in]
def place(i):
    return i // 6, (i % 6) * 5
words = (len(fields) + 5) // 6
macros = "".join("#define %s int(bitfieldExtract(UberSel[%d][%d], %d, 5))\n" % (n, place(i)[0] // 4, place(i)[0] % 4, place(i)[1]) for i, n in enumerate(fields))
header = "#version 460 core\n#extension GL_EXT_samplerless_texture_functions : require\n"
rov = "#extension GL_ARB_fragment_shader_interlock : require\n#extension GL_ARB_shader_image_load_store : require\n"


def for_test(source):
    # Both outputs of the blend seen: as two targets. A target of floats: nothing is rounded away.
    source = re.sub(r"layout\(location = 0, index = 1\) out", "layout(location = 1) out", source)
    source = source.replace("location = 0, index = 0", "location = 0")
    return source.replace("rgba8) uniform restrict coherent image2D RtImageRov", "rgba32f) uniform restrict coherent image2D RtImageRov")


def compile_one(name, text):
    path = f"{work}/{name}.frag"
    with open(path, "w") as f:
        f.write(text)
    r = subprocess.run(["glslangValidator", "-V", "--target-env", "vulkan1.1", "-S", "frag", path, "-o", f"{work}/{name}.spv"], capture_output=True, text=True)
    if r.returncode == 0:
        os.unlink(path)
        if OPT: # (as the device does: shaderc's performance level)
            subprocess.run([OPT, "-O", f"{work}/{name}.spv", "-o", f"{work}/{name}.spv"], check=True)
    return r.returncode == 0, r.stdout


push = "layout(offset = 16) uvec4 UberSel;"
assert push in uber
uber_test = for_test(uber.replace(push, "layout(offset = 0) uvec4 UberSel[%d];" % ((words + 3) // 4)))
jobs, lines, kinds = [], [], {}
draws = list(alone()) + [selector(i) for i in range(count)]
for i, s in enumerate(draws):
    k = kind(s)
    if k is None:
        continue
    key = "".join(str(v) for v in k.values())
    kinds[key] = k
    text = header + rov + "#define HAS_FEEDBACK_LOOP_LAYOUT 1\n#define FRAGMENT_SHADER 1\n#define PS_DEPTH_FEEDBACK_SUPPORT 1\n"
    text += "".join(f"#define {n} {v}\n" for n, v in s.items()) + for_test(tfx)
    packed = [0] * 16
    for f, n in enumerate(fields):
        packed[place(f)[0]] |= s[n] << place(f)[1]
    outputs = 0 if s["PS_NO_COLOR"] else 1 if s["PS_NO_COLOR1"] else 2
    said = " ".join(f"{n}={v}" for n, v in s.items() if v) or "nothing"
    jobs.append((f"own{i}", text))
    lines.append((f"own{i}", f"own{i} {key} {outputs} " + " ".join(map(str, packed)) + " | " + said))
for key, k in kinds.items():
    jobs.append(("uber" + key, header + "".join(f"#define UBER_{n} {v}\n" for n, v in k.items()) + macros + uber_test))

with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
    results = dict(zip([j[0] for j in jobs], pool.map(lambda j: compile_one(*j), jobs)))
for key in kinds:
    if not results["uber" + key][0]:
        sys.exit(f"the general shader's kind {key} does not compile:\n" + results["uber" + key][1])
# (Selectors no game's draw has can be ones tfx.glsl itself does not compile for.)
good = [line for name, line in lines if results[name][0]]
with open(work + "/draws.txt", "w") as f:
    f.write("\n".join(good) + "\n")
bad = len(lines) - len(good)
with open(work + "/optimised.txt", "w") as f:
    f.write("yes\n" if OPT else "no\n")
if not OPT:
    print("ubershaders: no spirv-opt (spirv-tools): the shaders are not optimised as the emulator's are, the last bit of a float NOT LOOKED AT")
print(f"ubershaders: {len(kinds)} kinds of the general shader and {len(good)} draws' own compile"
      + (f"; tfx.glsl does not compile for {bad} of the made-up draws" if bad else ""))
if bad:
    print("  the first:", next(n for n, line in lines if not results[n][0]), next(results[n][1] for n, line in lines if not results[n][0]).split("\n")[1])
