"""Walk the before/after menu as the game would, including relocated row objects."""
from pathlib import Path
import struct
import sys

src = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(src/'qssr'))
from menu import SIZES,BASES,LIST_ID,ROWS, extend, layout, tab


def read_tab(header):
    start, end = layout.g_names(header)
    records = {int(m[1],16):bytearray.fromhex(m[4]) for m in layout.LINE.finditer(header[start:end])}
    mem = tab.Mem(records)
    labels = dict(tab.old_labels(mem)[0])
    rows = {}
    for (ptr,) in struct.iter_unpack('<Q', records[tab.ROW_LIST][:-8]):
        obj = ptr-tab.BASE
        assert obj % 8 == 0, hex(obj)
        title = mem.q(obj+0x60)-tab.BASE
        value = mem.q(obj+0x10)-tab.BASE
        words = struct.unpack('<20I',mem.rd(title,80))
        assert words[4] not in rows
        rows[words[4]] = (title,value,words,mem.rd(obj+0x40,8))
        if title>=tab.TITLES:
            for off,delta in ((0,0x18),(0x20,0x28),(0x28,0x58)):
                assert mem.q(obj+off)==ptr+delta
    assert mem.q(tab.ROW_LIST+8*len(rows))==0
    return labels,rows


def test_menu():
    original = (src/'game/01.003.001/data_tab.h').read_text()
    labels,rows = read_tab(original)
    extended,new = read_tab(extend(original))
    experimental,live_rows = read_tab(extend(original,live_input=True))
    input_desc=tab.joaat('vip_qssr_input_desc')
    assert 'restart' in extended[input_desc] and 'Experimental' in experimental[input_desc]
    assert experimental=={**extended,input_desc:experimental[input_desc]}
    assert new.keys()==live_rows.keys()
    assert labels.items()<=extended.items()
    assert rows.items()<=new.items()
    assert len(new)==len(rows)+4
    assert SIZES==('1440p','1112p','1080p','960p','900p','846p','720p','480p','1440p','2160p')
    assert BASES=={69:14,70:22}
    priorities = set()
    for _,_,words,_ in new.values():
        slot=(words[2],words[9])
        assert slot not in priorities
        priorities.add(slot)
    for slot,key,text,description,limit in ROWS:
        title,value,words,metadata = new[tab.joaat(key)]
        assert words[2]==tab.SECTIONS['performance'][0] and words[11]-words[10]==limit
        if slot==71:
            assert words[6:8]==(1,0) and words[10:13]==(0,100,1)
        elif limit:
            low=BASES[slot]
            assert words[6:8]==(2,LIST_ID) and words[10:15]==(low,low+limit,1,low,low+limit)
            for j in range(low,low+limit+1):
                assert extended[tab.joaat(f'vip_qssr_size_{j-14}')]==SIZES[j-14]
        assert value==tab.VALUES+4*slot
        assert extended[words[4]]==text and extended[words[5]]==description
        assert int.from_bytes(metadata[:4],'little')==tab.joaat(key+'_row')
        assert metadata[4]==(6 if limit else 0)
    print('Original menu entries and all four Performance controls verified')


if __name__=='__main__':
    test_menu()
