import pefile, sys, capstone
pe=pefile.PE('Runaway.exe'); base=pe.OPTIONAL_HEADER.ImageBase
text=[s for s in pe.sections if s.Name.startswith(b'.text')][0]; tb=text.get_data(); tva=base+text.VirtualAddress
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
a=int(sys.argv[1],16); n=int(sys.argv[2],0)
for i in md.disasm(tb[a-tva:a-tva+n],a): print('%x  %s %s'%(i.address,i.mnemonic,i.op_str))
