"""Offscreen functional tests. Runs actual HLSL via SPIR-V and OpenGL, not D3D9."""
from validate_hlsl import root, variants
import subprocess
import tempfile
from pathlib import Path
import numpy as np
import moderngl as gl
import re

ctx=gl.create_standalone_context(require=430,backend='egl')
print(ctx.info['GL_RENDERER'])
def glsl(name,cube=False):
    for shader,entry,stage,defines in variants():
        if entry==name and ('HAS_CUBE' in defines)==cube and (entry!='VSMain' or ('HAS_NORMAL' in defines and 'NO_COLOR' not in defines and 'NO_UV' not in defines)):
            break
    else:
        raise ValueError(name)
    with tempfile.TemporaryDirectory() as folder:
        f=Path(folder)/'program.spv'
        subprocess.run(['glslangValidator','-D','--hlsl-dx9-compatible','-V','-S',stage,'-e',entry,
                        *['-D'+d+'=1' for d in defines],str(root/'src'/(shader+'.hlsl')),'-o',str(f)],
                        check=True,stdout=subprocess.DEVNULL)
        return subprocess.check_output(['spirv-cross',str(f),'--version','430','--no-es','--flatten-ubo'],text=True)

vertex="""#version 430
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 col;
layout(location = 2) out vec3 uvw;
layout(location = 3) out vec3 view;
layout(location = 4) out vec3 base;
layout(location = 5) out vec4 weighted;
layout(location = 6) out vec3 reflection;
void main(){
 uv = vec2((gl_VertexID<<1)&2,gl_VertexID&2);
 gl_Position = vec4(uv*2.-1.,0.,1.);
 col = vec4(1.);
 base = vec3(uv,1.);
 uvw=vec3(uv+vec2(.125,0),1.);
 weighted=vec4(.5,.5,.5,1.);
 reflection=vec3(1.,0.,0.);
 view=vec3(0,0,20);
}"""
w,h=256,16
y,x=np.indices((h,w))
src=np.stack([x,(x+71)%256,255-x,(x+y)%256],axis=2).astype('f4')/255
texture=ctx.texture((w,h),4,src.tobytes(),dtype='f4')
texture.filter=(gl.NEAREST,gl.NEAREST)
texture.use(0)
fbo=ctx.simple_framebuffer((w,h),components=4,dtype='f4')
fbo.use()
def shader(name,cube=False):
    prog=ctx.program(vertex_shader=vertex,fragment_shader=glsl(name,cube))
    vao=ctx.vertex_array(prog,[])
    def draw(regs):
        if regs is not None:
            prog['_Global'].write(regs.astype('f4').tobytes())
        vao.render(gl.TRIANGLES,vertices=3)
        return np.frombuffer(fbo.read(components=4,dtype='f4'),dtype='f4').reshape(h,w,4)
    return draw
def check(a,b):
    np.testing.assert_allclose(a,b,rtol=0,atol=2e-6)
check(shader('CopyPS')(None),src)
post=shader('PostPS')
regs=np.zeros((7,4),'f4')
regs[0]=[1,1,1,1]
regs[1]=[w,h,1,0]
regs[2]=[31,31,31,1]
patterns=re.findall(r'\{([\d, ]+)\}',(root/'src/dither.hpp').read_text())
patterns=[np.fromstring(s,sep=',') for s in patterns if s.count(',')==15]
assert len(patterns)==12
regs[3:]=patterns[1].reshape(4,4)/16
ps1=np.array([[-4,0,-3,1],[2,-2,3,-1],[-3,1,-4,0],[3,-1,2,-2]])
for scale in [1,2,4]:
    regs[0,3]=scale
    result=post(regs)
    expected=np.floor((np.rint(src[:,:,:3]*255)+ps1[y//scale%4,x//scale%4,None])/8).clip(0,31)/31
    check(result[:,:,:3],expected)
    check(result[:,:,3],src[:,:,3])
regs[2,:3]=255
check(post(regs),src)
regs[2,:3]=[31,63,255]
regs[0,3]=1
for i,pattern in enumerate(patterns):
    regs[1,2]=int(i==1)
    for mode in range(3):
        offset=(.5 if i in (0,9) else 2 if i==4 else 0) if mode==0 else 0
        regs[3:]=(pattern.reshape(4,4)+offset)/(100 if i>=10 else 16)
        regs[1,3]=mode
        result=post(regs)
        assert np.isfinite(result).all() and result.min()>=0 and result.max()<=1
        check(result[:,:,3],src[:,:,3])
        if mode==0:
            check(result[:,:,2],src[:,:,2])
        for channel in [0,1]:
            values=result[:,:,channel]*regs[2,channel]
            np.testing.assert_allclose(values,np.rint(values),atol=1e-5)
regs[2,3]=0
dark=post(regs)
regs[2,3]=2
assert post(regs)[:,:,:3].mean()>dark[:,:,:3].mean()
regs[0,2]=0
regs[1,2:]=[2,0]
regs[2,:3]=31
floored=post(regs)
check(floored[:,:,:3],np.floor(src[:,:,:3]*31)/31)
palette=ctx.texture((2,1),4,np.array([[1,0,0,1],[0,1,0,1]],dtype='f4').tobytes(),dtype='f4')
palette.filter=(gl.NEAREST,gl.NEAREST)
palette.use(1)
regs[1,2]=3
mapped=post(regs)
check(mapped[:,:,1],(floored[:,:,:3].mean(axis=2)>.5).astype('f4'))
check(mapped[:,:,3],src[:,:,3])
print('PASS: cPrecision truncation and palette sampling')
print('PASS: PS1 signed matrix, RGB555, RGB overrides, 12 patterns x 3 modes, scene cell scale, alpha')
mesh=shader('PSMain')
regs=np.zeros((5,4),'f4')
regs[4]=[0,0,0,1]
regs[3]=[0,8,w,h]
check(mesh(regs),src)
for limit in [64,32,16]:
    step=w//limit
    regs[4]=[limit,0,h//step,1]
    check(mesh(regs),src[y//step*step+step//2,x//step*step+step//2])
regs[4]=[0,0,0,1]
regs[3,0]=1
check(mesh(regs),np.roll(src,-6,axis=1))
regs[3,0]=0
regs[1]=[1,3,10,30]
fog=mesh(regs)
check(fog[:,:,:3],src[:,:,:3]/2)
check(fog[:,:,3],src[:,:,3])
regs[1]=[2,3,10,19]
fbo.clear()
check(mesh(regs),np.zeros_like(src))
regs[1,0]=0
regs[2,3]=1
regs[4,3]=1.5
check(mesh(regs)[:,:,:3],src[:,:,:3]*.75)
print('PASS: texture grid, passthrough, bounded affine UV, color interpolation, vehicle brightness, fog')
# Render a full triangle through the pixel shader including clipping at the eye.
def gouraud_fixture():
    vs=vertex[:vertex.index('void main')]+"""
    in vec3 point;
    in vec4 paint;
    void main(){
        float z=point.z;
        gl_Position=vec4(point.xy,z-.2,z);
        col=paint;
        base=vec3(0.,0.,z*z);
        uvw=vec3(0.,0.,z);
        weighted=vec4(paint.rgb,1.)*max(z,0.);
        view=point;
        reflection=vec3(1.,0.,0.);
        uv=vec2(0.);
    }"""
    pr=ctx.program(vertex_shader=vs,fragment_shader=glsl('PSMain'))
    vbo=ctx.buffer(reserve=84)
    va=ctx.vertex_array(pr,[(vbo,'3f 4f','point','paint')])
    constants=np.zeros((5,4),'f4')
    constants[4]=[0,1,0,1]
    def render(points,colors,amount):
        vbo.write(np.column_stack([points,colors]).astype('f4').tobytes())
        constants[2,3]=amount
        pr['_Global'].write(constants.tobytes())
        fbo.clear()
        va.render(gl.TRIANGLES,vertices=3)
        return np.frombuffer(fbo.read(components=4,dtype='f4'),dtype='f4').reshape(h,w,4)
    colors=np.array([[.2,.7,.5,.5],[.6,.4,.5,.7],[.9,.2,.5,.9]])
    bary=np.stack([1-(x+.5)/(2*w)-(y+.5)/(2*h),(x+.5)/(2*w),(y+.5)/(2*h)],axis=2)
    for depths in [[1,2,1],[1,128,1]]:
        points=np.array([[-1,-1,1],[3,-1,1],[-1,3,1]])*np.array(depths)[:,None]
        weights=bary/depths
        weights/=weights.sum(axis=2,keepdims=True)
        reference=weights@colors
        normal=render(points,colors,0)
        check(normal,reference)
        full=render(points,colors,1)
        if depths[1]==2:
            check(full[:,:,:3],(bary@colors)[:,:,:3])
        else:
            assert abs(full-normal).max()<.01
        check(full[:,:,3],normal[:,:,3])
        check(render(points,colors,.5),(full+normal)*.5)
    points=[[-2,-1,1],[2,-1,1],[0,2,-1]]
    full=render(points,colors,1)
    normal=render(points,colors,0)
    mask=normal[:,:,3]>0
    assert mask.sum()>w*h//2
    assert np.isfinite(full).all()
    assert np.all(full[mask]>=colors.min(axis=0)-2e-6) and np.all(full[mask]<=colors.max(axis=0)+2e-6)
    check(full[:,:,3],normal[:,:,3])
    check(full[mask,2],np.full(mask.sum(),.5))
    print('PASS: screen-linear Gouraud, strength, alpha, depth ratio 128:1, clipped RGB, constant channel')
gouraud_fixture()
reflect=shader('PSMain',True)
cube=ctx.texture_cube((2,2),4,np.full((6,2,2,4),.25,dtype='f4').tobytes(),dtype='f4')
cube.filter=(gl.NEAREST,gl.NEAREST)
cube.use(1)
regs[2,3]=0
regs[4]=[0,0,0,1]
check(reflect(regs)[:,:,:3],src[:,:,:3]*.25)
regs[4,1]=-1
check(reflect(regs)[:,:,:3],np.minimum(1,src[:,:,:3]+.25))
check(reflect(regs)[:,:,3],src[:,:,3])
print('PASS: cube add and multiply, preserved alpha')
vs=glsl('VSMain')
prog=ctx.program(vertex_shader=vs,varyings=['_entryPointOutput_pos','_entryPointOutput_color'])
data=np.array([[.13,-.17,1.22,1.,1.,1.,1.,0.,0.,0.,0.,1.]],dtype='f4')
buf=ctx.buffer(data.tobytes())
vao=ctx.vertex_array(prog,[(buf,'3f 4f 8x 3f','i_pos','i_color','i_normal')])
out=ctx.buffer(reserve=32)
regs=np.zeros((74,4),'f4')
for first in [0,4,8,42]:
    regs[first:first+4]=np.eye(4)
regs[2,3]=1
regs[3,3]=0
regs[12]=[320,240,1,0]
regs[48]=[1/64,1/64,-1/64,1]
def transform():
    prog['_Global'].write(regs.tobytes())
    vao.transform(out,mode=gl.POINTS,vertices=1)
    return np.frombuffer(out.read(),dtype='f4')
p=transform()
check(p[:2]/p[3],[17/160,-17/120])
regs[47,2]=1
check(transform()[:4],[6/64*1.22,-9/64*1.22,1.22,1.22])
regs[17,3]=1
regs[13]=[.8,.4,.2,.6]
regs[12,3]=1
regs[18]=[0,0,-1,100]
regs[26]=[1,1,1,1]
check(transform()[4:],regs[13])
regs[50,:3]=[.13,-.17,2.22]
regs[58]=[2,0,0,1]
regs[66]=[.5,2,0,0]
for kind in [1,2]:
    regs[34,3]=kind
    check(transform()[4:],[.4,.2,.1,.6])
regs[18,3]=.1
check(transform()[4:],[0,0,0,.6])
print('PASS: screen and view-space snap, directional/point/spot attenuation and range')
# Seam inserts must interpolate the same already-snapped endpoints as their owners.
prog=ctx.program(vertex_shader=glsl('StitchVS'),varyings=['_entryPointOutput_pos'])
pts=np.array([[-.31,.27,1.21,1.3],[.75,.41,1.92,2.1],[-.61,-.77,3.54,3.6]],dtype='f4')
buf=ctx.buffer(np.concatenate([pts.flatten(),np.array([.5,.25],'f4')]).tobytes())
vao=ctx.vertex_array(prog,[(buf,'4f 4f 4f 2f','a','b','c','t')])
out=ctx.buffer(reserve=16)
regs=np.zeros((prog['_Global'].array_length,4),dtype='f4')
regs[12]=[320,240,1,0]
regs[48]=[1/64,1/64,-1/64,1]
for view in (0,1):
    regs[47,2]=view
    result=transform()
    ref=pts.copy()
    if view:
        ref[:,:2]=np.floor(ref[:,:2]/ref[:,3:]*64)/64*ref[:,3:]
    else:
        grid=np.array([160,-120])
        ref[:,:2]=np.floor(ref[:,:2]/ref[:,3:]*grid+.5)/grid*ref[:,3:]
    check(result,.25*ref[0]+.5*ref[1]+.25*ref[2])
print('PASS: seam interpolation after snapping in both grids')

# Optional reconstructed LAe2 OBJ. Compare projected displacement on real mesh vertices.
import sys
if len(sys.argv)>1:
    points=np.array([line.split()[1:4] for line in Path(sys.argv[1]).open() if line.startswith("v ")],dtype='f4')
    cam=np.median(points,axis=0)
    pts=points-cam
    pts=pts[:,[0,2,1]]
    pts[:,2]+=10
    pts=pts[(pts[:,2]>1)&(np.abs(pts[:,0])<pts[:,2])&(np.abs(pts[:,1])<pts[:,2])]
    prog=ctx.program(vertex_shader=glsl('VSMain'),varyings=['_entryPointOutput_pos'])
    regs=np.zeros((prog['_Global'].array_length,4),dtype='f4')
    regs[:4]=np.eye(4);regs[2,3]=1;regs[3,3]=0
    regs[12,2]=.85;regs[47,2]=1
    regs[48]=[1/128,1/128,-1/64,1]
    buf=ctx.buffer(pts.copy().tobytes())
    vao=ctx.vertex_array(prog,[(buf,'3f','i_pos')])
    out=ctx.buffer(reserve=16*len(pts))
    prog['_Global'].write(regs.tobytes())
    vao.transform(out,mode=gl.POINTS,vertices=len(pts))
    result=np.frombuffer(out.read(),dtype='f4').reshape(-1,4)
    orig=pts[:,:2]/pts[:,2:]
    delta=(orig-result[:,:2]/result[:,3:])*128
    assert np.isfinite(delta).all() and delta.max()<.851 and delta.min()>-.001
    for lo,hi in [(1,40),(40,120),(120,1000)]:
        band=delta[(pts[:,2]>=lo)&(pts[:,2]<hi)]
        print(lo,hi,len(band),band.mean(),band.max())
        assert len(band)>20 and .25<band.mean()<.6

    # Full turn in 0.1-degree increments, including vertices across the eye plane.
    road=False
    verts=[]
    for line in Path(sys.argv[1]).open():
        if line.startswith('o '):
            road='road' in line.lower()
        if road and line.startswith('v '):
            verts.append(line.split()[1:4])
    v=np.unique(np.array(verts,float),axis=0)
    p=v-v[0]
    p=p[(np.linalg.norm(p[:,:2],axis=1)<50)&(abs(p[:,2])<2)]
    p[:,2]-=1.5
    yaw=np.arange(3600)*np.pi/1800
    x=p[:,0,None]*np.cos(yaw)-p[:,1,None]*np.sin(yaw)
    w=p[:,0,None]*np.sin(yaw)+p[:,1,None]*np.cos(yaw)
    data=np.stack([x,np.broadcast_to(p[:,2,None],w.shape),w],axis=-1).astype('f4').reshape(-1,3)
    buf=ctx.buffer(data.tobytes())
    vao=ctx.vertex_array(prog,[(buf,'3f','i_pos')])
    out=ctx.buffer(reserve=16*len(data))
    vao.transform(out,mode=gl.POINTS,vertices=len(data))
    result=np.frombuffer(out.read(),dtype='f4').reshape(-1,4)
    assert np.isfinite(result).all()
    assert np.all(result[:,2:]==data[:,2:])
    bound=np.maximum(data[:,2:],0)*.85/128+4e-6
    assert np.all(abs(result[:,:2]-data[:,:2])<=bound)
    print('PASS: LAe2 road sweep, unchanged Z/W and bounded XY for',len(data),'positions')
