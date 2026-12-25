import struct,sys,math
b=open(sys.argv[1],'rb').read();i=4;t0=None
while i<len(b):
    c=b[i:i+1];ns=struct.unpack_from('<q',b,i+1)[0];i+=9;t0=t0 or ns
    if c==b'T': print(b[i:i+ns].decode()); i+=ns; t0=None; continue
    if c==b'I': i+=24
    elif c==b'W': i+=8
    elif c==b'U': print('U',struct.unpack_from('<fiffffiii',b,i)); i+=36
    elif c==b'B': print('%.2f BOZULDU'%((ns-t0)/1e9))
    elif c==b'K':
        d=struct.unpack_from('<i3f3f4f3f3fffffii',b,i); i+=4+4*(3+3+4+3+3+4)+8; n=d[-1]; i+=13*n
        if int(ns/1e9*30)%6==0: print('%.2f d%d p %.2f %.2f %.2f v %.2f %.2f %.2f ba %.2f %.2f %.2f f %.0f +-%.0fcm n%d'%((ns-t0)/1e9,d[0],*d[1:7],*d[14:17],d[17],d[19]*100,n))
