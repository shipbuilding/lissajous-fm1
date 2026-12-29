import sys,glob
from PIL import Image
fs=sorted(glob.glob(sys.argv[1]+"/*.png"));a,b,c,out=int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]),sys.argv[5]
fs=fs[a:b];z=int(sys.argv[6]) if len(sys.argv)>6 else 2;W=240*z+8
im=Image.new("RGB",(W*c,W*((len(fs)+c-1)//c)),(60,60,60))
for i,f in enumerate(fs): im.paste(Image.open(f).resize((240*z,240*z),0),(i%c*W+4,i//c*W+4))
im.save(out)
