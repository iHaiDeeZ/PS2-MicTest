"""Makes mic-test's disc image: SYSTEM.CNF + the ELF under a serial-style name, ISO9660 level 1.
  make-iso.py <elf> <out.iso>"""
import io, sys
import pycdlib

ELF_NAME = "SLUS_999.48"  # not a real game's serial
elf, out = sys.argv[1], sys.argv[2]
cnf = ("BOOT2 = cdrom0:\\%s;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n" % ELF_NAME).encode()
data = open(elf, "rb").read()
iso = pycdlib.PyCdlib()
iso.new(interchange_level=1, sys_ident="PLAYSTATION", vol_ident="MICTEST", app_ident_str="PLAYSTATION")
iso.add_fp(io.BytesIO(cnf), len(cnf), "/SYSTEM.CNF;1")
iso.add_fp(io.BytesIO(data), len(data), "/" + ELF_NAME + ";1")
iso.write(out)
iso.close()
print(out)
