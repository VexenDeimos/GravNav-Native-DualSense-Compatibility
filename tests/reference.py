"""Check the supplied DLL files strictly as data, without loading either DLL."""
from pathlib import Path
import hashlib, re, struct, sys
ROOT=Path(__file__).resolve().parents[1]

def check(ok, explanation):
    if not ok:
        raise ValueError(explanation)

def num(b,start,fmt='I'):
    return struct.unpack_from('<'+fmt,b,start)[0]

def mapped(data):
    pe=num(data,60)
    check(data[:2]==b'MZ' and data[pe:pe+4]==b'PE\0\0' and num(data,pe+4,'H')==0x8664 and
          num(data,pe+24,'H')==0x20B and num(data,pe+22,'H')&0x2000,'Expected an x64 DLL')
    size=num(data,pe+80)
    check(0<size<0x4000000,'Unexpected image size')
    image=bytearray(size)
    offset=pe+24+num(data,pe+20,'H')
    for i in range(num(data,pe+6,'H')):
        pos=offset+40*i
        dest,length,source=struct.unpack_from('<III',data,pos+12)
        check(source+length<=len(data) and dest+length<=size,'Bad section')
        image[dest:dest+length]=data[source:source+length]
    exp=num(data,pe+136)
    n,func,names,ordinals=struct.unpack_from('<IIII',image,exp+24)
    exports={}
    for i in range(n):
        start=num(image,names+4*i)
        key=bytes(image[start:image.index(0,start)]).decode('ascii')
        exports[key]=num(image,func+num(image,ordinals+2*i,'H')*4)
    return image, exports, num(data,pe+8)

def metadata(img,exports,name,version):
    check('SFSEPlugin_Load' in exports, 'No load export')
    k=exports['SFSEPlugin_Version']
    check(num(img,k)==1 and num(img,k+4)==version and num(img,k+528)==0x01100F40,'Wrong SFSE release or runtime')
    check(img[k+8:k+9+len(name)]==name+b'\0','Unexpected plugin name')
    return k

def check_original(path):
    raw=path.read_bytes()
    plugin=(ROOT/'src/Plugin.cpp').read_text(encoding='utf8')
    array=plugin.partition('constexpr BYTE expected[]={')[2].partition('};')[0]
    digest=bytes(int(d,16) for d in re.findall(r'0x([0-9a-f]+)',array))
    check(len(raw)==0x24a200 and hashlib.sha256(raw).digest()==digest,'Not the reviewed GravNav 2.0.1 DLL')
    image,exp,stamp=mapped(raw)
    check(stamp==0x6b307924 and len(image)==0x28f000,'Unexpected GravNav binary')
    check(metadata(image,exp,b'GravNav',0x02000010)==0x234410,'Unexpected metadata location')
    profile=(ROOT/'src/GravNav201.h').read_text(encoding='utf8')
    constants={k:int(v,16) for k,v in re.findall(r'(\w+)=0x([0-9a-fA-F]+)',profile)}
    def rva(s): return int(s,16) if s.startswith('0x') else constants[s]
    functions=re.findall(r'\{(\w+),0x([a-fA-F0-9]+)ULL\}',profile)
    check(len(functions)==13,'Function inventory')
    for k,sig in functions:
        check(num(image,rva(k),'Q')==int(sig,16), 'Renderer mismatch at '+k)
    calls=re.findall(r'\{(0x\w+),(\w+),(\w+)(?:,(0xE9))?\}',profile)
    check(len(calls)==52,'Call inventory')
    for address,name,route,op in calls:
        site=rva(address)
        check(image[site]==(0xe9 if op else 0xe8) and site+5+num(image,site+1,'i')==rva(name),'Unexpected call for '+route)
        check((site%4096)<=4091,'Unexpected cross-page call')
    # Scan the original code to ensure that no press, held-state or capture
    # branch was missed, including the held-Cross tail jump.
    for entry in ('readCount','readDown','takeHold','setMask','frameInput'):
        target=constants[entry]
        expected={rva(addr) for addr,name,_,_ in calls if name==entry}
        observed={m.start() for m in re.finditer(b'[\xe8\xe9]',image[0:0x19ad51])
                  if m.start()>=0x1000 and m.start()+5+num(image,m.start()+1,'i')==target}
        check(observed==expected,'Incomplete coverage for '+entry)
    for i,offset,size in ((0xe8929,2,6),(0xd2b06,2,7),(0xb186f,3,7)):
        check(i+size+num(image,i+offset,'i')==constants['padHints'],'Bad prompt flag')
    check(0x3d187+num(image,0x3d183,'i')==constants['usingPad'],'Bad pad state')
    check(image[constants['prefix']:constants['prefix']+7]==b'Xenon_\0','Bad cached prefix')
    check(num(image,constants['platform'])==0xffffffff,'Bad platform')
    print('PASS  Original GravNav 2.0.1, version, SHA256, 13 functions, 52 branches and controller fields')

def check_patch(path):
    raw=path.read_bytes()
    image,exp,_=mapped(raw)
    name=b'GravNav_DualSenseCompatibility'
    metadata(image,exp,name,0x01000000)
    check(set(exp)=={'SFSEPlugin_Load','SFSEPlugin_Version'},'Unexpected exports')
    for s in (b'GravNav DualSense Compatibility v1.0.0',b'SAD_RegisterEdgeActionV1',b'SAD_TakeEdgeActionV1',
              b'SAD_IsEdgeActionMappedV1',b'SAD_CompanionGameplayBlockV1',b'GravNav.ToggleMenu'):
        check(s+b'\0' in raw,'Missing '+s.decode())
    check('1.0.0.0'.encode('utf-16le') in raw and
          struct.pack('<IIIIII',0xfeef04bd,0x10000,0x10000,0,0x10000,0) in raw,'Windows metadata missing')
    fix=raw.index(struct.pack('<IIIIII',0xfeef04bd,0x10000,0x10000,0,0x10000,0))
    check(not (num(raw,fix+28)&0x3),'Debug or prerelease flags detected')
    check(b'Test 2' not in raw and 'Test 2'.encode('utf-16le') not in raw,'Old build label')
    print('PASS  v1.0.0 x64 patch, version, SFSE exports and optional SAD API names')
    print('SHA256',hashlib.sha256(raw).hexdigest().upper())

if __name__=='__main__':
    if not 2<=len(sys.argv)<=3: raise SystemExit('python tests/reference.py <original GravNav.dll> [patch.dll]')
    check_original(Path(sys.argv[1]))
    if len(sys.argv)==3: check_patch(Path(sys.argv[2]))
