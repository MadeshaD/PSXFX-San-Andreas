"""Validate all embedded variants with glslang and SPIRV-Tools."""
from pathlib import Path
import tempfile,subprocess
root=Path(__file__).resolve().parents[1]
def variants():
    for k in range(8):
        yield 'psx','VSMain','vert',[name for bit,name in [(1,'HAS_NORMAL'),(2,'NO_COLOR'),(4,'NO_UV')] if k&bit]
    yield 'psx','VSMain','vert',['HAS_NORMAL','HAS_CUBE']
    yield 'psx','VSMain','vert',['HAS_NORMAL','HAS_CUBE','NO_COLOR']
    yield 'psx','PSMain','frag',['PIXEL_STAGE','HAS_CUBE']
    yield 'psx','StitchVS','vert',['HAS_NORMAL']
    yield 'psx','PSMain','frag',['PIXEL_STAGE']
    yield 'effects','CopyPS','frag',[]
    yield 'effects','PostPS','frag',[]
if __name__=='__main__':
    with tempfile.TemporaryDirectory() as temp:
        out=Path(temp)/'shader.spv'
        for file,entry,stage,defines in variants():
            args=['glslangValidator','-D','--hlsl-dx9-compatible','-V','-S',stage,'-e',entry,*['-D'+d+'=1' for d in defines],str(root/'src'/(file+'.hlsl')),'-o',str(out)]
            subprocess.run(args,check=True)
            subprocess.run(['spirv-val',str(out)],check=True)
            print('PASS',entry,*defines)
