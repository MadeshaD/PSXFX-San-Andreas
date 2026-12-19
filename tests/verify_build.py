"""Static post-build checks for the x86 ASI and its settings."""
from pathlib import Path
import configparser,re,struct,subprocess
root=Path(__file__).resolve().parents[1]
src=root/'src'
ini=configparser.ConfigParser(interpolation=None)
ini.optionxform=str
ini.read(root/'PSXFX.SA.ini')
keys=set(ini['PSX'])
code='\n'.join((src/f).read_text() for f in ('settings.hpp','atmosphere.hpp'))
cfg=set(re.findall(r'(?:IniFloat|Integer)\(L"(\w+)"',code))
for a,b in re.findall(r'ReadWeatherFog\(L"(\w+)",\s*L"(\w+)"',code):
    cfg.update([a,b])
assert cfg==keys, (cfg-keys,keys-cfg)
print('PASS:',len(cfg),'INI settings match the code')
asi=root/'PSXFX.SA.asi'
raw=asi.read_bytes()
pe=struct.unpack_from('<I',raw,60)[0]
machine,sections=struct.unpack_from('<HH',raw,pe+4)
assert machine==0x14c and raw[pe:pe+4]==b'PE\x00\x00'
assert struct.unpack_from('<H',raw,pe+22)[0]&0x2000
assert b'InitializeASI\x00' in raw
start=pe+24+struct.unpack_from('<H',raw,pe+20)[0]
text=None
for i in range(sections):
    name,size,va,n,offset=struct.unpack_from('<8sIIII',raw,start+i*40)
    if name.rstrip(b'\x00')==b'.text':
        text=raw[offset:offset+n]
assert text
prefix=bytes.fromhex('ff742410'*4+'50e8')
assert text.count(prefix)==1
pos=text.index(prefix)
assert text[pos+22:pos+25]==bytes.fromhex('c21000')
target=pos+22+struct.unpack_from('<i',text,pos+18)[0]
assert 0<=target<len(text)
for shader in ['psx.hlsl','effects.hlsl']:
    assert (src/shader).read_text().encode() in raw
info=subprocess.check_output(['objdump','-p',str(asi)],text=True)
libs={name.lower() for name in re.findall('DLL Name: (.*)',info)}
assert libs=={'kernel32.dll','msvcrt.dll','user32.dll'},libs
print('PASS: x86 DLL, InitializeASI, atomic bridge, embedded HLSL, imports',sorted(libs))
