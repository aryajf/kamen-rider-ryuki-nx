"""prep.py <keluar> <textures.pak> <disc.bin>
Gambar TIM di disc yang tidak punya versi HD di paket -> <tekstur>-<palet>.rgb.png (latar diisi
warna tetangga), .a.png (alpha), .s.png (bit 15). Lalu Real-ESRGAN 4x, lalu fin.py."""
import struct,zlib,sys,os,re
import numpy as np
from PIL import Image
d=open(sys.argv[3],'rb').read()
u=b''.join(d[i+24:i+2072] for i in range(0,len(d),2352))
out=sys.argv[1]; os.makedirs(out,exist_ok=True)
hd=open(sys.argv[2],'rb').read(4<<20); im,en=struct.unpack_from('<2I',hd,8)
E=[struct.unpack_from('<4I',hd,32+im*32+i*16) for i in range(en)]
pack={t for t,_,_,_ in E}
if len(sys.argv)>4: pack-={int(x.split('-')[0],16) for x in os.listdir(sys.argv[4])}   # hasil upscale sebelumnya
seen=set()
for mm in re.finditer(rb'\x10\0\0\0[\x08\x09]\0\0\0',u):
    i=mm.start(); f=struct.unpack_from('<I',u,i+4)[0]; p=i+8; m=f&3
    if i%4: continue
    k,x,y,cw,ch=struct.unpack_from('<I4H',u,p)
    if k!=12+cw*ch*2 or not cw or x+cw>1024 or y+ch>512: continue
    cl=np.frombuffer(u,'<u2',cw*ch,p+12).reshape(ch,cw); p+=k
    k,x,y,w,h=struct.unpack_from('<I4H',u,p)
    if not w or not h or x+w>1024 or y+h>512 or not 0<=k-(12+w*h*2)<4: continue
    t=zlib.crc32(u[p+12:p+12+w*h*2])
    if t in pack or t in seen: continue
    seen.add(t); n='%08x_%08x'%(i,t)
    k,_,_,w,h=struct.unpack_from('<I4H',u,p); b=u[p+12:p+12+w*h*2]
    W=w*[4,2,1][m]
    if W*h<1000 or n=='00f49000_b2aa7578' or m>1 or cl is None: print('lewat',n,W,h,m); continue
    a=np.frombuffer(b,'u1'); a=a if m==1 else np.stack([a&15,a>>4],1).ravel(); a=a.reshape(h,W); s=256 if m==1 else 16
    done=set()
    for r in range(cl.shape[0]):
        for o in range(0,cl.shape[1]-s+1,s):
            c=cl[r,o:o+s]; key='%x-%x'%(zlib.crc32(b),zlib.crc32(c.tobytes()))
            if key in done: continue
            done.add(key); q=c[a].astype(int); al=q!=0
            rgb=np.stack([q&31,q>>5&31,q>>10&31],2); rgb=(rgb<<3|rgb>>2).astype(float)
            kn=al.copy()
            for _ in range(20):
                if kn.all() or not kn.any(): break
                P=np.pad(rgb*kn[...,None],((1,1),(1,1),(0,0))); K=np.pad(kn.astype(float),1)
                S=sum(np.roll(P,(y,x),(0,1)) for y in(-1,0,1) for x in(-1,0,1))[1:-1,1:-1]; N=sum(np.roll(K,(y,x),(0,1)) for y in(-1,0,1) for x in(-1,0,1))[1:-1,1:-1]
                g=~kn&(N>0); rgb[g]=S[g]/N[g][:,None]; kn|=g
            Image.fromarray(rgb.astype('u1')).save(f'{out}/{key}.rgb.png')
            if not al.all(): Image.fromarray(np.repeat((al*255).astype('u1')[...,None],3,2)).save(f'{out}/{key}.a.png')
            st=(q>>15)>0
            if st.mean()>.02 or (st.any() and not al.all()): Image.fromarray((st*255).astype('u1')).save(f'{out}/{key}.s.png')
            print(n,'%.2f'%st.mean(),key,W,h,'alpha %.2f'%(1-al.mean()),'stp',int((q>>15).any()),'baris',r)
