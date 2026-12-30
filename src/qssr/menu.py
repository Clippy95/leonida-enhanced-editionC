"""Extend only the experimental PS5 build's copy of the Performance section."""
import re
import struct
import sys
from pathlib import Path

src = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(src/'port'))
import layout
import tabrows as tab

# Near 1.30x at 1440p, GTA truncates to 1976x1112, both multiples of 8.
INPUTS = (1440,1112,1080,960,900,846,720,480)
OUTPUTS = (1440,2160)
DEFAULT_INPUT = 1080

ROWS = [
    (68,'vip_qssr','QSSR', 'Switch between QSSR and TAA.',0),
    (69,'vip_qssr_input','QSSR Input', 'Scene resolution. Applies on restart.',len(INPUTS)-1),
    (70,'vip_qssr_output','QSSR Output', 'Upscaled image. Applies on restart.',len(OUTPUTS)-1),
    (71,'vip_qssr_sharpness','QSSR Sharpness', 'Sharpen the QSSR image. Set to 0 to disable sharpening.',100),
]

SIZES = tuple(f'{n}p' for n in INPUTS+OUTPUTS)
LIST_ID,_,WEATHER = tab.LISTS['vip_weather']
BASES = {69:len(WEATHER),70:len(WEATHER)+len(INPUTS)}

def extend(header, *, live_input=False):
    start,end=layout.g_names(header)
    records={int(m[1],16):bytearray.fromhex(m[4]) for m in layout.LINE.finditer(header[start:end])}
    code={a:b for a,b in records.items() if not 0xe6e1000<=a<tab.TAB_END}
    data={a:b for a,b in records.items() if a not in code}
    pointers={int(a,16) for a in re.findall(r'0x[0-9a-f]+',layout.POINTERS.search(header)[1])}
    defines=layout.DEFINE.findall(header)
    layout.verify(header,data,code,sorted(pointers),sorted(defines))
    mem=tab.Mem(data)
    labels,first=tab.old_labels(mem)
    vtable=mem.rd(mem.q(first)-tab.BASE,64)
    row_list=data[tab.ROW_LIST]
    game_vt=mem.q(mem.q(tab.ROW_LIST)-tab.BASE+0x18)
    # Repack labels and the original row objects that follow them. Only the
    # row list and each object's three self-pointers move with these objects.
    objects={a:b for a,b in data.items() if tab.LABELS<=a<tab.TITLES and len(b)==104}
    if len(objects)!=len(tab.ROWS) or row_list[-8:]!=bytes(8):
        raise ValueError('Unexpected starting tab layout')
    pointers={p for p in pointers if not tab.LABELS<=p<tab.TITLES}
    for a in list(data):
        if tab.LABELS<=a<tab.TITLES:
            del data[a]
    for slot,key,title,desc,_ in ROWS:
        if slot==69 and live_input:
            desc='Experimental. Applies after scrolling stops or when QSSR is switched on.'
        labels.extend([(tab.joaat(key),tab.text_ok(title)),(tab.joaat(key+'_desc'),tab.text_ok(desc))])
    for i,size in enumerate(SIZES):
        labels.append((tab.joaat(f'vip_qssr_size_{i}'),tab.text_ok(size)))
    if len(dict(labels))!=len(labels):
        raise ValueError('Duplicate tab text key')
    area,relocs=tab.label_area(labels,vtable)
    pointers.update(relocs)
    for i in range(0,len(area),tab.CHUNK):
        data[tab.LABELS+i]=area[i:i+tab.CHUNK]
    dest=(tab.LABELS+len(area)+7)&~7
    for off in range(0,len(row_list)-8,8):
        old=mem.q(tab.ROW_LIST+off)-tab.BASE
        if old not in objects:
            continue
        obj=objects.pop(old)
        for field in (0,0x20,0x28):
            target=struct.unpack_from('<Q',obj,field)[0]
            struct.pack_into('<Q',obj,field,target+dest-old)
        data[dest]=obj
        pointers.update(dest+i for i in tab.ROW_POINTERS)
        struct.pack_into('<Q',row_list,off,tab.BASE+dest)
        dest+=104
    if objects or dest>tab.TITLES:
        raise ValueError('Old row objects do not fit the label area')

    if any(slot==used for slot,*_ in ROWS for used,*_ in tab.ROWS):
        raise ValueError('QSSR menu slot occupied')
    first_title=tab.TITLES+80*len(tab.ROWS)
    base_value=tab.VALUES
    for i,(slot,key,_,_,limit) in enumerate(ROWS):
        record=first_title+80*i
        obj=first_title+80*len(ROWS)+104*i
        value=base_value+4*slot
        if slot>=tab.SLOTS or obj+104>tab.TABS:
            raise ValueError('New row outside menu reservation')
        data[record]=tab.title_record("performance",tab.joaat(key),tab.joaat(key+'_desc'),980-i,limit,LIST_ID if slot in BASES else 0)
        if slot in BASES:
            lo=BASES[slot]
            struct.pack_into('<5I',data[record],40,lo,lo+limit,1,lo,lo+limit)
        data[obj]=tab.row_object(obj,value,record,limit!=0,game_vt,key)
        pointers.update(obj+j for j in tab.ROW_POINTERS)
        pointers.add(tab.ROW_LIST+len(row_list)-8)
        row_list[-8:]=struct.pack('<QQ',tab.BASE+obj,0)
        defines.extend([(f'#define OWNTOG_TITLE_{slot} ',f'{record+16:X}'),(f'#define OWNTOG_VAL_{slot} ',f'{value:X}')])
    if tab.ROW_LIST+len(row_list)>0xe806040:
        raise ValueError('Menu list too large')
    layout.check_pointers(data,pointers)
    result=layout.write(header,data,code,sorted(pointers),sorted(defines))
    layout.verify(result,data,code,sorted(pointers),sorted(defines))
    print(f'QSSR: verified {len(row_list)//8-1} menu rows and {len(pointers)} relocated pointers')
    return result

def sizes_header():
    # The menu is sorted. Leonida stores choice zero by clearing every
    # alternative, so exchange the default and the first entry for storage.
    stored = list(INPUTS)
    default = INPUTS.index(DEFAULT_INPUT)
    stored[0], stored[default] = stored[default], stored[0]
    keys = [f'"QSSR input {n}p"' for n in stored[1:]]
    labels = [f'"{n}p"' for n in stored]
    return '\n'.join([
        '#pragma once',
        '/* Generated from qssr/menu.py. Zero in settings means the default. */',
        f'#define QS_INPUT_COUNT {len(INPUTS)}',
        f'#define QS_OUTPUT_COUNT {len(OUTPUTS)}',
        f'#define QS_DEFAULT_SLOT {default}u',
        '#define QS_INPUT_KEYS '+', '.join(keys),
        '#define QS_INPUT_LABELS '+', '.join(labels),
        '#define QS_INPUT_LINES '+', '.join(map(str,stored)),
        '#define QS_INPUT_GROUPS '+', '.join('{'+key+', 0, PAYLOAD_DATA(1)}' for key in keys),
        '',
    ])

def generate(folder, *, live_input=False):
    (folder/'qssr_sizes.h').write_text(sizes_header(),encoding='utf-8')
    stock=(src/'game/01.003.001/data_tab.h').read_text()
    header=extend(stock,live_input=live_input)
    # Keep data_tab.h intact and emit only the alternate tables and new row IDs.
    start,end=layout.g_names(header)
    pointers=layout.POINTERS.search(header)[1]
    extra=sorted(set(layout.DEFINE.findall(header))-set(layout.DEFINE.findall(stock)))
    if len(extra)!=2*len(ROWS):
        raise ValueError('QSSR changed existing row IDs')
    alternate=['#pragma once', 'static const struct pline qs_names[] = {'+header[start:end]+'};',
               'static const uint32_t qs_names_ptrs[] = {\n'+pointers+'};']
    alternate.extend(f'{name}0x{value}u' for name,value in extra)
    (folder/'qssr_tab.h').write_text('\n'.join(alternate)+'\n',encoding='utf-8')
