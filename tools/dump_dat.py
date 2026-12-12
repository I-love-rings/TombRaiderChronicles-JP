import sys,struct
def load(p):
    d=open(p,'rb').read()
    ng,npsx,npc,lg,lpsx,lpc=struct.unpack_from('<6H',d,0)
    n=ng+npsx+npc
    offs=struct.unpack_from('<%dH'%n,d,12)
    base=12+2*n
    strs=[]
    for o in offs:
        e=d.index(b'\x00',base+o) if False else None
        s=bytearray()
        i=base+o
        while d[i]!=0:
            s.append(d[i]^0xA5); i+=1
        strs.append(bytes(s))
    return (ng,npsx,npc,lg,lpsx,lpc),strs,d
if __name__=='__main__':
    h,strs,d=load(sys.argv[1])
    print(h,len(d))
    enc=sys.argv[2] if len(sys.argv)>2 else 'latin-1'
    for i,s in enumerate(strs):
        print(i,repr(s.decode(enc,'replace')))
