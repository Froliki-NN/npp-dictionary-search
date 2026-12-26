"""Check actual RT_DIALOG resources in the PE DLL, not strings in C++ code."""
import re, struct, sys
from pathlib import Path

def dialogs(path):
    b=path.read_bytes()
    u16=lambda p: struct.unpack_from('<H',b,p)[0]
    u32=lambda p: struct.unpack_from('<I',b,p)[0]
    pe=u32(0x3c); opt=pe+24
    count=u16(pe+6); sections=opt+u16(pe+20)
    def offset(rva):
        for i in range(count):
            at=sections+i*40
            size,va,rawsize,raw=struct.unpack_from('<IIII',b,at+8)
            if va<=rva<va+max(size,rawsize): return raw+rva-va
        raise AssertionError('RVA outside PE sections')
    dd=opt+(112 if u16(opt)==0x20b else 96)
    root=offset(u32(dd+16)); result={}
    def walk(rel,ids):
        at=root+rel
        n=u16(at+12)+u16(at+14)
        for i in range(n):
            name,target=struct.unpack_from('<II',b,at+16+i*8)
            key=name if not name&0x80000000 else 'named'
            if target&0x80000000: walk(target&0x7fffffff,ids+[key])
            else:
                rva,size=struct.unpack_from('<II',b,root+target)
                if ids and ids[0]==5: result[ids[1]]=b[offset(rva):offset(rva)+size]
    walk(0,[])
    return result

rc=Path(__file__).resolve().parents[1]/'src/plugin.rc'
source=rc.read_text(encoding='utf-8')
for argument in sys.argv[1:]:
    path=Path(argument); data=dialogs(path); tested=0
    for name,rid in [('IDD_PANEL',101),('IDD_IMPORT',102)]:
        block=source.split(name+' DIALOGEX',1)[1].split('\nEND',1)[0]
        for label in re.findall(r'"([^"\n]*)"',block):
            if not label or not any(ord(c)>127 for c in label): continue
            assert label.encode('utf-16le')+b'\0\0' in data[rid], f'{path.name}: dialog {rid}, wrong encoding: {label}'
            corrupt=label.encode('utf-8').decode('cp1252',errors='replace').encode('utf-16le')
            assert corrupt not in data[rid], f'{path.name}: mojibake found: {label}'
            tested+=1
    print(f'PASS {path}: {tested} non-ASCII dialog strings verified as UTF-16; both dialogs checked')
