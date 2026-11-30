# A CSAVE tape image with a password (ID 71) from one without (ID 70):
#   python3 make_password_tap.py tap/TEST64.tap AB tap/TEST64-PASS.tap
# The password block goes after the name block, in the name's format
# (PC-1403-Ref Shared/Tape-Format.md, "File name and password", "Checksum"):
# F5, the characters, 00s, sent in reverse, low nibble first, then its
# checksum. The name block's checksum is checked by the same rule first.
import sys
def cs(bs):
    s=0
    for b in bs:
        s+=b>>4
        if s>0xFF: s=(s+1)&0xFF
        s=(s+(b&0xF))&0xFF
    return s
src=open(sys.argv[1],'rb').read()
name=src[1:9]; assert cs(name)==src[9], (hex(cs(name)),hex(src[9]))
pw=sys.argv[2].encode()
ram=bytes([0xF5])+pw+bytes(7-len(pw))           # F5, characters, 00s (in RAM)
tape=bytes(((b&0xF)<<4)|(b>>4) for b in reversed(ram))  # reversed, low nibble first
out=bytes([0x71])+name+bytes([src[9]])+tape+bytes([cs(tape)])+src[10:]
open(sys.argv[3],'wb').write(out)
