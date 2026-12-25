#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# The console's TFX fragment shaders for a set of draws in the ordered view, old and new order.
import subprocess
import sys
src=open(sys.argv[2]).read()
out=sys.argv[1]
names="FST WMS WMT ADJS ADJT AEM_FMT PAL_FMT DST_FMT DEPTH_FMT CHANNEL_FETCH URBAN_CHAOS_HLE TALES_OF_ABYSS_HLE AEM TFX TCC ATST AFAIL FOG BLEND_HW A_MASKED FBA LTF AUTOMATIC_LOD MANUAL_LOD COLCLIP DATE TCOFFSETHACK REGION_RECT BLEND_A BLEND_B BLEND_C BLEND_D BLEND_MIX ROUND_INV FIXED_ONE_A IIP SHUFFLE SHUFFLE_SAME PROCESS_BA PROCESS_RG SHUFFLE_ACROSS READ16_SRC WRITE_RG FBMASK COLCLIP_HW RTA_CORRECTION RTA_SRC_CORRECTION DITHER DITHER_ADJUST ZCLAMP ZFLOOR PABE SCANMSK TEX_IS_FB NO_COLOR NO_COLOR1 ZTST AA1 ABE ANISOTROPIC_FILTERING ROV_COLOR ROV_DEPTH ROV_LATE_LOCK".split()
base=dict(IIP=1,TCC=1,LTF=1,NO_COLOR1=1,ROV_COLOR=1,ROV_DEPTH=1,ZTST=2,ABE=1)
al=dict(BLEND_A=0,BLEND_B=1,BLEND_C=0,BLEND_D=1)      # Cs*As + Cd*(1-As)
add=dict(BLEND_A=0,BLEND_B=2,BLEND_C=0,BLEND_D=1)     # Cs*As + Cd
V={
 'opaque-hwfilter':dict(base,LTF=0,AUTOMATIC_LOD=1),
 'alpha-hwfilter':dict(base,LTF=0,AUTOMATIC_LOD=1,**al),
 'add-hwfilter-fog':dict(base,LTF=0,FOG=1,**add),
 'alpha-atst-keep':dict(base,LTF=0,AUTOMATIC_LOD=1,ATST=2,AFAIL=0,**al),
 'alpha-bilinear4':dict(base,LTF=1,WMS=2,WMT=2,**al),
 'alpha-pal8-bilinear':dict(base,LTF=1,PAL_FMT=3,**al),
 'alpha-pal8-point':dict(base,LTF=0,PAL_FMT=3,**al),
 'alpha-fbonly':dict(base,LTF=0,ATST=2,AFAIL=1,**al),
 'alpha-aniso16':dict(base,LTF=0,ANISOTROPIC_FILTERING=16,AUTOMATIC_LOD=1,**al),
 'zread-add':dict(base,LTF=0,ROV_DEPTH=2,**add),
 'fbmask-dither16':dict(base,LTF=0,FBMASK=1,DITHER=2,DST_FMT=2,**al),
 'date-pabe':dict(base,LTF=0,DATE=5,PABE=1,**al),
 'untextured':dict(base,TFX=4,**al),
 'coloronly':dict(base,LTF=0,ROV_DEPTH=0,ZTST=0,AUTOMATIC_LOD=1,**al),
 'zfloor-rgbonly':dict(base,LTF=0,ZFLOOR=1,ZCLAMP=1,ATST=2,AFAIL=5,**al),
 'texisfb':dict(base,LTF=0,TEX_IS_FB=1,**al),
}
for n,sel in V.items():
  for late in (0,1):
    d=dict.fromkeys(names,0); d.update(sel); d['ROV_LATE_LOCK']=late
    s="#version 460 core\n#extension GL_EXT_samplerless_texture_functions : require\n#define HAS_FEEDBACK_LOOP_LAYOUT 1\n#extension GL_ARB_fragment_shader_interlock : require\n#extension GL_ARB_shader_image_load_store : require\n#define FRAGMENT_SHADER 1\n#define PS_DEPTH_FEEDBACK_SUPPORT 1\n"
    s+="".join(f"#define PS_{k} {v}\n" for k,v in d.items())+src
    f=f"{out}/{n}.{late}.frag"; open(f,'w').write(s)
    r=subprocess.run(['glslangValidator','-V','--target-env','vulkan1.1','-S','frag',f,'-o',f+'.spv'],capture_output=True,text=True)
    if r.returncode: print(n,late,r.stdout[-600:]); sys.exit(1)
    r=subprocess.run(['spirv-val','--target-env','vulkan1.1',f+'.spv'],capture_output=True,text=True)
    if r.returncode: print(n,late,'VAL',r.stderr)
open(out+'/names','w').write("\n".join(V))
