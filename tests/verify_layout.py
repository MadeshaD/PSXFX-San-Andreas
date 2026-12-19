"""Static check against user-supplied PE files. No game files are written."""
import re
from pathlib import Path
from struct import unpack_from
import sys
src = Path(__file__).resolve().parents[1] / 'src'
calls = {0x619cf4:0x7f2f70,0x53eaba:0x726090,0x53eabf:0x53df40,0x53ead3:0x53e170,
         0x53eb12:0x53e230,0x53e227:0x7046e0,0x746350:0x7f84f0,0x619d2e:0x7f2e70,
         0x586500:0x734e90,0x4a20ae:0x4a1410,0x4a21aa:0x4a1410,0x4a3d74:0x4a1410,0x4a3e73:0x4a1410}
calls[0x57ca47]=0x538950
calls.update(dict.fromkeys((0x5744fd,0x57d162,0x57d2a6),0x7f8a90))
calls.update(dict.fromkeys((0x57d0ea,0x57d11a,0x57d136),0x7f84e0))
for a,b in re.findall(r'\{(0x[\dA-F]{6}),\s*(0x[\dA-F]{6}),', (src/'atmosphere.hpp').read_text()):
    calls[int(a,16)]=int(b,16)
def check(path):
    img=path.read_bytes()
    pe=unpack_from('<I',img,60)[0]
    assert img[pe:pe+4]==b'PE\x00\x00'
    machine,n=unpack_from('<HH',img,pe+4)
    base=unpack_from('<I',img,pe+52)[0]
    assert machine==0x14c and base==0x400000
    start=pe+24+unpack_from('<H',img,pe+20)[0]
    sec=[unpack_from('<IIII',img,start+40*i+8) for i in range(n)]
    def read(va,size):
        for _,rva,length,off in sec:
            k=va-base-rva
            if 0<=k<=length-size:
                return img[off+k:off+k+size]
        raise ValueError(hex(va))
    anchors=re.findall(r'match\(\s*(0x[\da-f]+),\s*"([^"]+)"',(src/'hook_sites.hpp').read_text(),re.I)
    passed=0
    for a,s in anchors:
        data=bytes.fromhex(s.replace('\\x',''))
        passed+=data==read(int(a,16),len(data))
    assert len(anchors)==5 and passed>=4
    assert len(calls)==34
    assert read(0x57ca3d,10)==bytes.fromhex('8d87cc0000006a045056')
    assert read(0x7f84f0,10)==bytes.fromhex('a12c248e00578b7c2408')
    assert read(0x757875,5)==bytes.fromhex('ffd083c410')
    assert read(0x4a13da,6)==bytes.fromhex('893564aea900')
    invalid=[]
    for a,b in calls.items():
        op,rel=unpack_from('<Bi',read(a,5))
        if (op!= (0xe9 if a==0x53e227 else 0xe8)) or a+5+rel!=b:
            invalid.append(hex(a))
    print(path.name, len(img), 'bytes',f'{passed}/5 anchors',len(calls)-len(invalid),'/',len(calls),'reference calls',invalid)
    assert not invalid
if __name__=='__main__':
    if len(sys.argv)<2:
        sys.exit('Usage: python verify_layout.py GTA_SA.EXE [GTA_SA2.EXE ...]')
    for file in sys.argv[1:]:
        check(Path(file))
