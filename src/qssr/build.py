"""Validate both local inputs, then compile only Leonida's renderer adapter."""
import hashlib
from pathlib import Path
import re
import struct
import sys

here = Path(__file__).resolve().parent
src = here.parent
from compile_device import compile_device, work
import menu

ELF_HASH = '799f90f5a8a36a0b12a97e3b45b4ccea20200dcdb2a27584130ca054f5a18c81'
MODULE_HASH = '3e038374368d196c9bc42cc0167e80a63f29d4413d7110e4233b3bfb3ae25a18'
# 01.003.001 uses one immediate for its AMM pool and nine for accounting.
# PSML context sizes measured on base PS5 at 1080p input. Round each to
# the game's 2 MiB pool alignment without changing virtual address ranges.
POOL_BYTES = 6236 << 20
ALIGN = 2 << 20
RESERVE = (79233024 + ALIGN - 1) & -ALIGN
RESERVE_4K = (170459136 + ALIGN - 1) & -ALIGN
POOL_SITES = (0x806e3b,0xc41dd8,0xc42009,0x63b8558,0x66c1db2,
              0x83f7794,0x83f7b84,0x84b84b4,0x8a6d8cc,0x8a6df48)
PRO = 0xe003cd0
# These imports are specific to the PS5 binary checked below.
GAME = dict(qs_allocate=0x8ec6980, qs_free=0x8ec6990, qs_is_pro=0x8ec7540,
            qs_canvas_width=0xbf9fc78, qs_canvas_height=0xcc8fff0,
            qs_selected=0xb32ed08, qs_provider=0xb32ed18, qs_taa=0xb32f990,
            qs_record=0x61f5780, qs_copy=0x61fbe40, qs_lod=0xe2af0c8, qs_lod_mode=0xe2af0c4,
            qs_default_scale=0x9bda204, qs_mask_slot=0xb32fd36,
            qs_continue_startup=0x6e7f4e0, qs_update_dimensions=0x64143a0)

def read_checked(path, expected):
    data = Path(path).read_bytes()
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f'Unsupported file {path}. Expected PPSA01547 01.003.001 and the inspected PSML 2b revision.')
    return data

def layout():
    header=(src/'game/01.003.001/data_qssr.h').read_text()
    return tuple(int(re.search(r'#define QS_'+key+r'\s+(0x\w+)u',header)[1],16)
                 for key in ('CODE','LIMIT','STATE','END','PM4','PM4_END'))

def jump(op, site, to):
    return bytes([op])+struct.pack('<i',to-(site+5))

def routes(text, symbols, state):
    def checked(site, old, new):
        if bytes(text[site:site+len(old)])!=old or len(new)>len(old):
            raise ValueError(f'Unexpected renderer instructions at {site:#x}')
        return site,old,new.ljust(len(old),b'\x90')
    # Leave provider selection, capabilities, history re-use and presentation
    # intact. Use only the graphics recorder with our transient view.
    site=GAME['qs_record']+0x36
    def compare(target):
        return b'\x80\x3d'+struct.pack('<i',target-(site+7))+b'\x01'
    yield checked(site,compare(PRO),compare(state))
    # The recorder walks the Pro exposure handle before dispatch, even when
    # PSML will ignore it. Pass a null optional descriptor instead. The
    # entry below is after all four mandatory textures have been prepared.
    site=0x61f5a43
    exposure=bytes.fromhex('488b41084885c07408488b4028488b5018')
    if bytes(text[site+len(exposure):site+len(exposure)+3])!=bytes.fromhex('488995'):
        raise ValueError('Unexpected PSML exposure assignment')
    yield checked(site,exposure,bytes.fromhex('31d2eb0d'))
    site=0x61f5ca0
    yield checked(site,jump(0xe8,site,0x423bd70),jump(0xe8,site,symbols['qs_draw']))
    # Native PSML mask path. Verify the shared TAA2 constant binding,
    # view flag, scene flag, and the same-size and scaled branches. None
    # of these instructions are replaced.
    checked(0x2889cf1,bytes.fromhex('bf92dcebe4be03000000'),b'')
    checked(0x2889d0e,bytes.fromhex('668905')+struct.pack('<i',GAME['qs_mask_slot']-0x2889d15),b'')
    checked(0x61f5e3f,bytes.fromhex('4180bf4c010000010f85b5060000'),b'')
    checked(0x61f5f03,bytes.fromhex('410fb7b730020000'),b'')
    checked(0x61f5f12,bytes.fromhex('498d9760010000b9d0000000'),b'')
    checked(0x61f5f4b,bytes.fromhex('41807d60010f8580050000'),b'')
    for site,target in ((0x61f5f59,0x61d2990),(0x61f5faa,0x61c8a40),
                        (0x61f5fc5,0x61c8a40),(0x61f61be,0xd57850),
                        (0x61f64e7,0x61d3120),(0x61f64fd,0x61c8a40)):
        checked(site,jump(0xe8,site,target),b'')
    site=0x61f98e0
    scale=b'\xc4\xe2\x79\x18\x05'+struct.pack('<i',GAME['qs_default_scale']-site-9)
    yield checked(site,scale+bytes.fromhex('c5f8138790000000c3'),jump(0xe9,site,symbols['qs_scale']))
    # Keep GTA's TAA provider and its auxiliary / pause paths. Intercept
    # normal apply so the recorded interval belongs to this invocation.
    for site in (0x61fa581,0x61fb169,0x61fb56e):
        checked(site,jump(0xe8,site,0x931b60),b'')
    checked(0x61fb1cd,bytes.fromhex('4180be98000000010f8525040000'),b'')
    # Standard unscaled history copy, then the provider's slot flip.
    checked(0x61fbe61,bytes.fromhex('83bf9c000000007446'),b'')
    checked(0x61fbece,bytes.fromhex('488b8f880000004885c97504488b4f58'),b'')
    checked(0x61fbee5,bytes.fromhex('0fb687d10100004c8b7908488b84c7780200004c8b7008'),b'')
    checked(0x61fbfcc,jump(0xe8,0x61fbfcc,0x248400),b'')
    checked(0x61fc000,bytes.fromhex('8a87d0010000b10128c1888fd00100008887d1010000c3'),b'')
    site=0x36f9c5d
    original=bytes.fromhex('488dbc24e0090000488d9424b00d0000ff5068')
    yield checked(site,original,original[:8]+jump(0xe8,site+8,symbols['qs_apply']))
    site=0x6414689
    yield checked(site,jump(0xe8,site,GAME['qs_update_dimensions']),jump(0xe8,site,symbols['qs_resize']))
    # Only after the main memory pool is successfully reserved. Keep the
    # original setup call and its error paths completely unchanged.
    site=0x84595c2
    if bytes(text[site-5:site])!=jump(0xe8,site-5,0x84b75c0):
        raise ValueError('Unexpected graphics memory startup order')
    startup=checked(site,jump(0xe8,site,GAME['qs_continue_startup']),jump(0xe8,site,symbols['qs_after_pool']))
    original=struct.pack('<Q',POOL_BYTES)
    if tuple(m.start() for m in re.finditer(re.escape(original),text))!=POOL_SITES:
        raise ValueError('Incomplete or changed direct memory accounting')
    for site in POOL_SITES:
        yield checked(site,original,struct.pack('<Q',POOL_BYTES-RESERVE))
    # Publish activation only after installing the entire budget.
    yield startup

def build(elf, module, *, debug=False, live_input=False):
    module_size=len(read_checked(module,MODULE_HASH))
    text=memoryview(read_checked(elf,ELF_HASH))[0x4000:0x4000+0x8ec92cc]
    code,limit,state,end,pm4,pm4_end=layout()
    work.mkdir(parents=True,exist_ok=True)
    menu.generate(work,live_input=live_input)
    script = 'ENTRY(qs_after_pool)\n'
    for name, addr in dict(GAME,qs=state).items():
        script+=f'{name} = {addr:#x};\n'
    script+='SECTIONS { . = '+hex(code)+''';
        .text : { *(.entry) *(.text*) *(.rodata*) }
        /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.llvm_addrsig) }
    }\n'''
    (work/'qssr.ld').write_text(script)
    # Keep the adapter inside the existing reservations in both modes.
    # The target CPU supports POPCNT for the alignment check.
    flags=['-fomit-frame-pointer','-mpopcnt']
    if debug: flags.append('-DLEONIDA_QSSR_DEBUG')
    if live_input: flags.append('-DLEONIDA_QSSR_LIVE_INPUT')
    blob,symbols=compile_device('qssr',code,limit,here,'-Oz',*flags)
    # Keep the packet validator separate from the startup adapter. The
    # space between them belongs to another Leonida setting.
    script=script.replace('ENTRY(qs_after_pool)','ENTRY(qs_apply)').replace(hex(code)+';',hex(pm4)+';')
    script+=f"qs_attempt = {symbols['qs_attempt']:#x};\n"
    script+=f"qs_snapshot = {symbols['qs_snapshot']:#x};\n"
    (work/'qssr_pm4.ld').write_text(script)
    packets,helper=compile_device('qssr_pm4',pm4,pm4_end,here,'-Oz','-fomit-frame-pointer','-fno-inline-functions')
    symbols['qs_apply']=helper['qs_apply']
    entries=list(routes(text,symbols,state))
    def values(data):
        return '{'+','.join(map(str,data))+'}'
    pool_start=len(entries)-1-len(POOL_SITES)
    if tuple(row[0] for row in entries[pool_start:-1])!=POOL_SITES:
        raise ValueError('Budget must be applied as a group before startup')
    lines=[f'#define QS_BUILT_LIVE_INPUT {int(live_input)}',
           '#if defined(LEONIDA_QSSR_LIVE_INPUT) != QS_BUILT_LIVE_INPUT',
           '#error "Rebuild the QSSR adapter and menu with the same live input setting as the host"',
           '#endif',
           f'#define QS_POOL_START {pool_start}u',
           f'#define QS_POOL_COUNT {len(POOL_SITES)}u',
           f'#define QS_POOL_MIB {(POOL_BYTES-RESERVE)>>20}u',
           f'#define QS_POOL_4K_MIB {(POOL_BYTES-RESERVE_4K)>>20}u',
           f'#define QS_MODULE_BYTES {module_size}u',
           'static const uint8_t qs_module_sha256[32] = '+values(bytes.fromhex(MODULE_HASH))+';',
           'static const struct qs_route qs_routes[] = {']
    for addr,old,new in entries:
        lines.append(f'    {{{addr:#x}u,{len(old)},{values(old)},{values(new)}}},')
    lines+=['};','static const uint8_t qs_packets[] = '+values(packets)+';',
            f'_Static_assert(QS_PM4=={pm4}u && QS_PM4_END=={pm4_end}u,"stale QSSR command layout");',
            'static const uint8_t qs_code[] = '+values(blob)+';',
            f'_Static_assert(QS_CODE=={code}u && QS_LIMIT=={limit}u && QS_STATE=={state}u && QS_END=={end}u,"stale QSSR layout");']
    (work/'qssr_code.h').write_text('\n'.join(lines)+'\n')
    print(f'QSSR: verified game and module, {len(menu.INPUTS)} input sizes, {len(entries)} graphics sites, {len(blob)} adapter + {len(packets)} frame bytes')
    return entries

if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('elf')
    parser.add_argument('module')
    parser.add_argument('--debug',action='store_true')
    parser.add_argument('--live-input',action='store_true')
    args=parser.parse_args()
    build(args.elf,args.module,debug=args.debug,live_input=args.live_input)
