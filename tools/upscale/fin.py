"""Hasil Real-ESRGAN + topeng aslinya -> <k>.png siap untuk hdpack.

  fin.py out/ hd/ in/     (in/ = hasil prep.py: .a.png topeng, .s.png bit 15)

Tepinya dibuat ulang dari topeng asli: alpha hasil upscale mempertahankan tangga
pikselnya, dan piksel paling luar gambar PS1 sering lebih terang (sisa potongan)."""
import os,sys
import numpy as np
from PIL import Image
def blur(a,s):
    r=int(3*s+1); k=np.exp(-np.arange(-r,r+1)**2/(2*s*s)); k/=k.sum()
    for ax in (0,1):
        p=np.pad(a,[(r,r) if i==ax else (0,0) for i in (0,1)],mode='edge')
        a=sum(k[i]*np.take(p,range(i,i+a.shape[ax]),ax) for i in range(2*r+1))
    return a
def morph(m,f):
    p=np.pad(m,1,mode='edge'); return f([p[1+y:p.shape[0]-1+y,1+x:p.shape[1]-1+x] for y in(-1,0,1) for x in(-1,0,1)],axis=0)
src,out,ing=sys.argv[1:4]; os.makedirs(out,exist_ok=True)
for n in sorted(os.listdir(src)):
    if not n.endswith('.rgb.png'): continue
    k=n[:-8]; c=np.asarray(Image.open(f'{src}/{n}').convert('RGB')); h,w=c.shape[:2]
    al=np.full((h,w),255,float)
    if os.path.exists(f'{ing}/{k}.a.png'):
        m=(np.asarray(Image.open(f'{ing}/{k}.a.png').convert('L'))>127).astype(float); z=w/m.shape[1]
        thick=morph(morph(m,np.min),np.max)                 # bagian yang tebalnya 3 teksel atau lebih
        up=lambda a: np.asarray(Image.fromarray((a*255).astype('u1')).resize((w,h),0))/255.0
        b=blur(up(m),.75*z); t=.46+.22*blur(up(thick),.75*z)/np.maximum(b,.05).clip(0,1)
        al=np.clip((b-t)*z*1.6/2+.5,0,1)*255                # ramp sekitar satu piksel hasil
    s=f'{ing}/{k}.s.png'
    if os.path.exists(s):  # teksel bit 15: 248 = padat, tetapi dikenali shader sebagai teksel campur
        st=np.asarray(Image.open(s).resize((w,h),0))>127; al=np.where(st,np.minimum(al,248),al)
    Image.fromarray(np.dstack([c,al.astype('u1')])).save(f'{out}/{k}.png')
print(len(os.listdir(out)))
