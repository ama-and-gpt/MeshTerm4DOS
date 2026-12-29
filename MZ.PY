import pathlib,struct,sys
p=pathlib.Path(sys.argv[1]).read_bytes()
assert len(p)<0xe000
size=32+len(p)
# DOS allocates 64 KiB near (stack/BSS) plus 25280 bytes for channel and contact names.
extra=4096+1580-(len(p)+15)//16
header=struct.pack('<14H',0x5a4d,size%512,(size+511)//512,0,2,extra,extra,0,0xfffc,0,0,0,0x1c,0)+bytes(4)
pathlib.Path(sys.argv[2]).write_bytes(header+p)
