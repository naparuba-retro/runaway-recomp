#!/bin/bash
# usage: bisect_text.sh "FUN_a FUN_b ..."  -> runs the native game with these extra functions kept as original code and reports the text-band pixel count per frame
cd /c/SOURCES/runaway
printf "# bisect\nFUN_00409070\nFUN_00409690\nFUN_0040a430\nFUN_00409b60\n" > native/original.txt
for f in $1; do echo $f >> native/original.txt; done
unset NATIVE_DIFF; python -I gen/gen_native.py > /dev/null 2>&1; rm -f native/native_extra.c build/bb_*.raw; python -I native/build_native.py 2>&1 | grep -c "built" > /dev/null
cd "/c/Games/Runaway - A Road Adventure" && timeout 70 /c/SOURCES/runaway/build/runaway_native.exe > /tmp/run.txt 2>&1
cd /c/SOURCES/runaway && python -I - <<'PY'
import struct, numpy as np, glob
out=[]
for f in sorted(glob.glob('build/bb_0[4-7]*.raw')):
    raw=open(f,'rb').read(); w,h,pitch,bpp=struct.unpack('<IIII',raw[:16]); px=raw[16:]
    a=np.frombuffer(px[:pitch*h],dtype=np.uint8).reshape(h,pitch)[:, :w*4].reshape(h,w,4)[:,:,[2,1,0]]
    out.append(int((a[686:768,0:900].max(axis=2)>100).sum()))
print('band px per frame:',out)
PY
grep -c "CRASH" /tmp/run.txt
