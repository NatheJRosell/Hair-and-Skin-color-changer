import re, bisect, collections, pefile, capstone, glob
pe = pefile.PE(glob.glob('out/plugins/SkinHairColor_core/*.dll')[0])
base = pe.OPTIONAL_HEADER.ImageBase
syms = {}
for line in open(glob.glob('build/**/trace.map', recursive=True)[0], errors='replace'):
    m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16})\s', line)
    if m and int(m[2], 16) >= base: syms.setdefault(int(m[2], 16) - base, m[1])
starts = sorted(syms)
def owner(rva):
    i = bisect.bisect_right(starts, rva) - 1
    return starts[i] if i >= 0 else None
img = pe.get_memory_mapped_image()
edges = collections.defaultdict(set)
for b in pe.DIRECTORY_ENTRY_BASERELOC:
    for e in b.entries:
        if e.type == 10:
            t = int.from_bytes(img[e.rva:e.rva+8], 'little') - base
            a, c = owner(e.rva), owner(t)
            if a is not None and c is not None: edges[a].add(c)
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64); md.detail = True; md.skipdata = True
text = [s for s in pe.sections if s.Characteristics & 0x20000000]
def isx(r): return any(s.VirtualAddress <= r < s.VirtualAddress + s.Misc_VirtualSize for s in text)
for i, s in enumerate(starts):
    if not isx(s): continue
    end = starts[i+1] if i+1 < len(starts) else s + 16
    for ins in md.disasm(img[s:end], s):
        if not ins.id: continue
        for op in ins.operands:
            t = None
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == capstone.x86.X86_REG_RIP: t = ins.address + ins.size + op.mem.disp
            elif op.type == capstone.x86.X86_OP_IMM and ins.mnemonic[0] in 'jc': t = op.imm
            if t is not None and t >= 0:
                o = owner(t)
                if o is not None and o != s: edges[s].add(o)
imports = {}
for d in pe.DIRECTORY_ENTRY_IMPORT:
    for i in d.imports:
        if i.name: imports[i.address - base] = i.name.decode()
want = ('CreateProcessW', 'ShellExecuteW', 'SetWindowsHookExW', 'SuspendThread', 'ClipCursor')
roots = [e.address for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]
inits = [s for s in starts if '??__E' in syms[s]]
def bfs(rs):
    prev = {r: None for r in rs}; q = collections.deque(rs)
    while q:
        x = q.popleft()
        for y in edges[x]:
            if y not in prev: prev[y] = x; q.append(y)
    return prev
for label, rs in (('exports', roots), ('initializers', inits)):
    prev = bfs(rs)
    for addr, name in imports.items():
        if name not in want: continue
        k = owner(addr)
        if addr not in prev and k not in prev: print(f'::notice title={label} {name}::not reached'); continue
        x = addr if addr in prev else k; path = []
        while x is not None: path.append(syms[x][:110]); x = prev[x]
        print(f'::notice title={label} {name}::' + ' <= '.join(path[:14]))
prev = bfs(roots + inits)
hits = sorted({syms[k].split('@?A0x')[0][:60] for k in prev if k is not None and k in syms and re.search(r'install|_hook_done|_start@|_shutdown@|_release@|g_folders|FolderLane|CreateThread|_beginthread|thread@std|steady_thread', syms[k])})
for n in range(0, len(hits), 25): print(f'::notice title=reach{n//25}::' + ' '.join(hits[n:n+25]))
