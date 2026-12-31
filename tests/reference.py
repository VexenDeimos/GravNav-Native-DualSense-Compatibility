"""Check the supplied DLL files strictly as data, without loading either DLL."""
from pathlib import Path
import hashlib, re, struct, sys
from collections import defaultdict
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


# Independent anchors for the two reviewed GravNav releases. Runtime routing
# uses the C++ profiles, not this optional offline verifier.
PROFILES = {
    '4EA186DA690AE53D3A1CAE02BDF7E30B3801E3275D843F381BC32B97E7F08012':
        ('2.0.1', 0x02000010, 0x19AD51, (0xE8929, 0xD2B06, 0xB186F, 0x3D180)),
    '84985ACF0C215E5E5E78D1730CF0AFADAA2838084B4B9E8B942F2503A4568C2B':
        ('2.1.0', 0x02010000, 0x19DE21, (0xE9419, 0xD31C6, 0xB1EBF, 0x3CFE0)),
}

def check_original(path):
    raw=path.read_bytes()
    digest=hashlib.sha256(raw).hexdigest().upper()
    check(digest in PROFILES,'Expected original GravNav 2.0.1 or 2.1.0, got SHA256 '+digest)
    version,packed,text_end,anchors=PROFILES[digest]
    header=ROOT/'src'/('GravNav'+version.replace('.','')+'.h')
    profile=header.read_text(encoding='utf8')
    check(re.search(r'\bsha256\s*\[\s*\]\s*=\s*"'+digest+r'"',profile),'Wrong profile SHA256')
    constants={k:int(v,16) for k,v in re.findall(r'(\w+)\s*=\s*0x([0-9a-fA-F]+)',profile)}
    def rva(s): return int(s,16) if s.startswith('0x') else constants[s]
    image,exp,stamp=mapped(raw)
    check(len(raw)==constants['fileSize'] and stamp==constants['stamp'] and
          len(image)==constants['imageSize'],'Unexpected GravNav binary')
    check(constants['versionValue']==packed and metadata(image,exp,b'GravNav',packed)==constants['versionRva'],
          'Unexpected GravNav version data')
    functions=re.findall(r'\{\s*(\w+)\s*,\s*0x([a-fA-F0-9]+)ULL\s*\}',profile)
    required={rva(k) for k in ('drawText','translate','line','style','invoke','ink','favLabel',
              'frameInput','takeHold','readDown','readCount','setMask')} | {anchors[3]}
    check(len(functions)==len(required)==13 and {rva(k) for k,_ in functions}==required,'Function inventory')
    for k,sig in functions:
        check(num(image,rva(k),'Q')==int(sig,16), 'Signature mismatch at '+k)
    # Both originals have the same ordered set of 257 text calls. Restrict
    # each drawing route to its reviewed UI fields, never arbitrary labels.
    refs=defaultdict(list)
    for m in re.finditer(b'[\xe8\xe9]',image[0:text_end]):
        i=m.start()
        if i>=0x1000:
            refs[i+5+num(image,i+1,'i')].append(i)
    draw=refs[constants['drawText']]
    check(len(draw)==257 and len(refs[constants['favLabel']])==1,'Unexpected renderer')
    expected={draw[i]:('drawText',role)
              for role,indices in [('Key',(246,247)),('Card',(4,105)),('Sentence',(43,84,85,86))]
              for i in indices}
    # Include every input call and the held-Cross tail jump on travel cards.
    for entry,route,count in [('favLabel','FavoriteName',1),('readCount','Presses',25),
                              ('readDown','PadDown',13),('takeHold','PadHold',1),
                              ('setMask','Capture',3),('frameInput','StartFrame',1)]:
        sites=refs[constants[entry]]
        check(len(sites)==count,'Unexpected branch count for '+entry)
        expected.update((site,(entry,route)) for site in sites)
    calls=re.findall(r'\{\s*(0x\w+)\s*,\s*(\w+)\s*,\s*(\w+)\s*(?:,\s*(0xE9)\s*)?\}',profile)
    check(len(calls)==len(expected)==52,'Call inventory')
    for address,name,route,op in calls:
        site=rva(address)
        check(expected.pop(site,None)==(name,route),'Wrong or duplicate route at '+address)
        check(image[site]==(0xe9 if op else 0xe8),'Unexpected opcode at '+address)
        check((site%4096)<=4091,'Unexpected cross-page call')
    write,favorite,travel,getter=anchors
    for i,op,size in ((write,b'\x88\x05',6),(favorite,b'\x80\x3d',7),(travel,b'\x44\x38\x2d',7)):
        check(image[i:i+len(op)]==op and i+size+num(image,i+len(op),'i')==constants['padHints'],
              'Bad prompt flag')
    check(getter+7+num(image,getter+3,'i')==constants['usingPad'],'Bad pad state')
    check(image[constants['prefix']:constants['prefix']+7]==b'Xenon_\0','Bad cached prefix')
    check(num(image,constants['platform'])==0xffffffff,'Bad platform')
    print('PASS  Original GravNav '+version+', version, SHA256, 13 functions, 52 branches including 9 prompt fields, and controller state')

def check_patch(path):
    raw=path.read_bytes()
    image,exp,_=mapped(raw)
    name=b'GravNav_DualSenseCompatibility'
    metadata(image,exp,name,0x01000010)
    check(set(exp)=={'SFSEPlugin_Load','SFSEPlugin_Version'},'Unexpected exports')
    for s in (b'GravNav DualSense Compatibility v1.0.1',b'SAD_RegisterEdgeActionV1',b'SAD_TakeEdgeActionV1',
              b'SAD_IsEdgeActionMappedV1',b'SAD_CompanionGameplayBlockV1',b'GravNav.ToggleMenu'):
        check(s+b'\0' in raw,'Missing '+s.decode())
    # VS_FIXEDFILEINFO: version 1.0.1.0 has both MS and LS words 0x00010000.
    fix=raw.find(struct.pack('<IIIIII',0xfeef04bd,0x10000,0x10000,0x10000,0x10000,0x10000))
    check(fix>=0 and raw.count('1.0.1.0'.encode('utf-16le'))>=2,'Windows metadata missing')
    check(not (num(raw,fix+28)&0x3),'Debug or prerelease flags detected')
    check(b'Test 2' not in raw and 'Test 2'.encode('utf-16le') not in raw,'Old build label')
    print('PASS  v1.0.1 x64 patch, version, SFSE exports and optional SAD API names')
    print('SHA256',hashlib.sha256(raw).hexdigest().upper())

if __name__=='__main__':
    if not 2<=len(sys.argv)<=3: raise SystemExit('python tests/reference.py <original GravNav.dll> [patch.dll]')
    check_original(Path(sys.argv[1]))
    if len(sys.argv)==3: check_patch(Path(sys.argv[2]))
