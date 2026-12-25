#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# What each shader does inside the ordered section, from "rov_test asm"'s listings: count_lock.py <shader folder>
import re
import sys
d=sys.argv[1]
def parts(f):
    L=[l.split(';')[0].strip() for l in open(f)]
    L=[l for l in L if l and not l.endswith(':') and not l.startswith('(')]
    i=max((k for k,l in enumerate(L) if l.startswith('s_sleep')),default=-1)
    # after the wait loop: the ordered section, to the message that ends it
    j=next(k for k,l in enumerate(L) if 'ORDERED_PS_DONE' in l)
    e=i+2; return L[:e],L[e:j]
kind=lambda L,p:sum(bool(re.match(p,l)) for l in L)
print(f"{'':22s}  inside the lock: instructions | texture fetches | waits for memory     whole shader")
for n in open(d+'/names').read().split():
    r=[]
    for l in '01':
        o,s=parts(f'{d}/{n}.{l}.frag.s'); r.append((len(s),kind(s,'image_(sample|gather|load_mip|get|msaa)|image_load .*dmask:0x\\w+ dim:SQ_RSRC_IMG_\\w+$'),kind(s,'s_waitcnt (vm|lgkm)'),len(o)+len(s)))
    a,b=r; print(f"{n:22s}  {a[0]:4d} -> {b[0]:4d} | {a[1]:2d} -> {b[1]:2d} | {a[2]:2d} -> {b[2]:2d}     {a[3]} -> {b[3]}")
