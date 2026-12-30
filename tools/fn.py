import pefile,sys,capstone,re
pe=pefile.PE('Runaway.exe'); base=pe.OPTIONAL_HEADER.ImageBase
text=[s for s in pe.sections if s.Name.startswith(b'.text')][0]; tb=text.get_data(); tva=base+text.VirtualAddress
a=int(sys.argv[1],16); lim=int(sys.argv[2])
i=a-tva
while i>0 and not (tb[i-1] in (0x90,0xcc) and tb[i] not in (0x90,0xcc) and (tb[i-2] in (0x90,0xcc) or tb[i-2]==0xc3)): i-=1
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); n=0
for ins in md.disasm(tb[i:i+4000],tva+i):
    print('%x  %s %s'%(ins.address,ins.mnemonic,ins.op_str)); n+=1
    if ins.mnemonic=='ret' or n>lim: break
