# Open64 for Iridium's EDG-to-WHIRL front end

This branch, `iridium-edg-whirl`, is Open64 `d69db73` with the fixes
that let its MIPS-target back end (`be`) compile the n32 WHIRL that
Iridium's EDG-to-WHIRL front end writes, for IRIX 6.5 (step 7 of that
front end: `docs/edg-whirl.md` in https://github.com/acerjanic/Iridium).

The front end writes WHIRL in MIPSpro 7.4's layout. Kintsugi's
`whirlconv to-open64` (https://github.com/acerjanic/kintsugi,
`toolchain/whirl`) converts it to Open64's, this back end compiles it
to assembly, Iridium's `fix-asm` rewrites that for IRIX's assembler, and
MIPSpro's `asm` and `ld32` make the program on IRIX. Iridium's
`eccw-irix -backend=open64` runs those steps through its relay
(`tools/edg-whirl/open64/be-open64`, `serve.sh --open64 DIR`).

Each commit on top of `d69db73` is one fix: first the 13 from the
Kintsugi workstream 5 handoff (building the MIPS back end on a modern
x86-64 Linux host), then Iridium's (what our WHIRL holds that Open64's
own front ends never write, the n32 register width, long double as
SGI's double-double on a little-endian host, and others). Each message
says what and why. GPL, as Open64.

## Building (podman, x86-64 Linux host)

The image (Ubuntu 20.04 and its compilers):

    FROM docker.io/library/ubuntu:20.04
    ENV DEBIAN_FRONTEND=noninteractive
    RUN apt-get update -qq && apt-get install -y -qq build-essential gcc g++ \
        make cmake flex bison perl gawk binutils libc6-dev zlib1g-dev \
        libncurses-dev libtinfo-dev python3 python-is-python3 texinfo \
        clang-11 llvm-11-dev libclang-11-dev

Run with this tree at `/open64` (writable: the libjson build writes into
it) and an empty build directory at `/build`, at most 4 jobs:

    podman run --rm --security-opt label=disable --cpus 4 \
        -v $PWD:/open64 -v $BUILD:/build open64-build bash /build/build.sh

First the x86-64 tools (`ir_b2a` and the rest), which the MIPS build's
makefiles start from:

    export CLANG_HOME=/usr/lib/llvm-11
    mkdir -p /build/tree && cd /build/tree
    /open64/configure --prefix=/opt/open64 --disable-jfe --disable-multilib \
        --disable-fortran --with-build-optimize=DEBUG
    make build -j4

Then the MIPS-target back end, in its own build directory
(`osprey/targdir_mips`) with a copy of `Makefile.gsetup` that allows an
x86-64 host with a MIPS target:

    export PATH=$CLANG_HOME/bin:$PATH
    cd /build/tree/osprey
    (cd targdir; find . -maxdepth 2 -name Makefile) | while read f; do
        mkdir -p targdir_mips/$(dirname $f); cp targdir/$f targdir_mips/$f; done
    python3 - <<'PY'
    import re
    s = open('Makefile.gsetup').read()
    blk = ''' ifeq ($(BUILD_ABI), I64BIT)
     ifneq ($(BUILD_ARCH), IA64)
      ABORT_BUILD = BUILD_ABI=I64BIT requires BUILD_ARCH=IA64
     endif
     endif'''
    s = s.replace(blk, ' # x86-64 host, MIPS target')
    s = re.sub(r'(BUILD_AREA\s*=\s*\S*/targdir)\n', r'\1_mips\n', s, count=1)
    open('Makefile.gsetup.mips', 'w').write(s)
    PY
    find targdir_mips -name Makefile |
        xargs sed -i 's|osprey/Makefile.gsetup$|osprey/Makefile.gsetup.mips|'
    cd /build/tree
    make -k NATIVE_BUILD_DIR=osprey/targdir_mips BUILD_TARGET=MIPS -j4 \
        be.so cg.so wopt.so ipl.so lno.so be

The result is `osprey/targdir_mips/be/be` with `be.so`, `cg.so`,
`wopt.so`, `lno.so` and `ipl.so` beside it in their directories. It runs
on the host directly (the build directory is what `serve.sh --open64`
takes). After a source change, the last `make` line alone rebuilds it.

## Running the back end

    LD_LIBRARY_PATH=$T/be:$T/cg:$T/wopt:$T/lno:$T/ipl \
    $T/be/be -PHASE:w:c -TARG:abi=n32 -TARG:isa=mips4 -TARG:processor=r10000 \
        -TARG:endian=big -TENV:PIC -G8 -O2 -LANG:=cplus -s -fs,out.s in.B

with `T=osprey/targdir_mips` under the build directory and `in.B` from
`whirlconv --no-sidecar to-open64`. The `-TARG:` options select n32, the
MIPS IV ISA and the R10000, big-endian; `-TENV:PIC -G8` give the
position-independent code IRIX's shared libraries need, as MIPSpro's
driver passes them. The phases follow MIPSpro's driver: `-PHASE:c` at
`-O0` and `-O1` (and with `-g`), `-PHASE:w:c` at `-O2`, `-PHASE:l:w:c`
at `-O3`. `-LANG:=ansi_c` for C, `-LANG:=cplus` for C++. The assembly
is GNU syntax; Iridium's `tools/edg-whirl/open64/fix-asm` turns it into
IRIX `as` input.

C++ exceptions (Iridium's step 9a): for the MIPS target this branch
writes MIPSpro's exception tables (`_MIPS_eh_region`,
`_MIPS_eh_region_supp`) and MIPSpro's frame descriptions (a `"z"`
`.debug_frame` whose FDEs carry the offset of their function's range
table), which IRIX's C++ runtime reads. IRIX's `as` must then run with
`-g0` (the assembly has its own `.debug_frame`), and Iridium's
`tools/edg-whirl/open64/ehreloc` turns the table references into the
section displacements (`R_MIPS_SCN_DISP`) IRIX's `as` cannot write.

GNU `as` (the Open64 lane's step 4b): Iridium now assembles this
branch's output with GNU binutils for `mips-sgi-irix6.5`, after
`tools/edg-whirl/open64/gas-prep`, which marks the table references as
`R_MIPS_SCN_DISP` relocations itself; `fix-asm` and `ehreloc` remain
only for Iridium's `ECCW_ASM=irix` comparison path. The same step made
a leaf routine that sets up `$gp` save and restore its caller's (n32
makes `$gp` callee-saved), which calls from a program into a shared
object built by this back end need.

Atomic built-ins (Iridium's Open64 step 3): MIPSpro's `__add_and_fetch`,
`__sub_and_fetch`, `__fetch_and_add`, `__fetch_and_sub`,
`__lock_test_and_set` and `__compare_and_swap` (4 and 8 bytes) become an
ll/sc loop between two `sync`s on MIPS, written as an asm op in
`be/cg/whirl2ops.cxx`; `__lock_release` and `__synchronize` were already
expanded in `be/cg/MIPS/expand.cxx`.

Also from step 3, found running STLport's library on IRIX: an n32
struct returned in integer registers has a last part shorter than a
register left-justified, as MIPSpro passes and returns it
(`be/com/wn_lower.cxx`); and cross-iteration write removal
(`be/cg/cio_rwtran.cxx`) keeps SGI's guard on MIPS, removing writes only
when the trip count is known, since without it a store sunk out of a
loop at `-O2` went through the wrong base register.

## Running on IRIX (branch `iridium-irix-host`, Iridium's Open64 step 5)

This branch is `iridium-edg-whirl-3` plus what it takes for `be` and its
`-O0` to `-O2` phases (`be.so`, `cg.so`, `wopt.so`) to run on IRIX 6.5
itself, cross-built on Linux with GCC 9.2 and SGUG-RSE's IRIX patches.
Iridium's `tools/edg-whirl/open64/build-irix-host.sh` builds it: it
replays this tree's Linux MIPS-target build commands for an IRIX host,
keeping the Linux configuration (`-Dlinux`; it changes Open64's output),
with libstdc++ and libgcc linked in statically, so each tool needs only
IRIX's `libc`, `libm` and `libdl`.

Each commit names the IRIX fact it answers. Most are headers and names
IRIX's libc lacks or spells otherwise (byte order from `<sys/endian.h>`,
`BZERO`/`BCOPY`, `strsignal`, `backtrace`, `alloca`, `mallinfo`,
`isfinite`, GNU symbol versions, gettext, the generic ABI's 64-bit
relocation records, the IA-64 relocation names libdwarf types its
relocations with), plus weak references to the functions no MIPS phase
defines (IRIX's `rld` resolves every symbol at load). The rest are
host assumptions the big-endian n32 host showed, each giving the x86
build's assembly:
- an F4 constant's unused word, and `EXTRACT_BITS`' bit positions, by
  byte order (`targ_const.cxx`, `wn_simp_code.h`, `ebo_special.cxx`);
- the DWARF producer writes the x86 build's (little-endian) byte order
  on any host, `WORDS_BIGENDIAN` where the host is big-endian, and the
  buffer's words are copied, not loaded misaligned (`em_dwarf.cxx`,
  libdwarf's `config.h`, `cgdwarf.cxx`);
- `qsort` in glibc's order (a stable merge sort) in `be` on IRIX, since
  IRIX's is not stable and the back end sorts equal keys.

With it, the IRIX `be` gives the x86 `be`'s assembly for all 242 of
Iridium's test pairs (`-O0` and `-O2`). On Linux the branch builds and
behaves as `iridium-edg-whirl-3` (the same 242 pairs, byte for byte).

## The inliner and IPA (branch `iridium-step6`, Iridium's Open64 step 6)

This branch is `iridium-irix-host` plus what Iridium's `-O3` (Open64's
inliner, then `be` with LNO) and `-IPA` need on IRIX:
- the inliner and `ipl` read MIPSpro's EH regions and `EH_REGION_SUPP`
  tables, which Iridium's front end writes as MIPSpro's `fecc` does, and
  on MIPS the inliner merges nothing into them (the back end links each
  range to its enclosing one from the regions' nesting);
- IPA's DST merge takes file 0 as no file, and merges the compile units in
  the order the pu tree names them, not the hash order of their addresses;
- IPA's whole-program check skips constants (their ST has no name);
- the IRIX frame descriptions survive a register reloaded before the walk
  has seen its save;
- `ipa.so`, `lw_inline`, `lno.so` and the IPA linker (`osprey/cygnus`,
  `--host=mips-sgi-irix6.5 --target=mips64-linux-gnu`) build for an IRIX
  host (`_S`, `PATH_MAX`, `basename`, `getline`/`asprintf`, `<ctype.h>`
  through `<inttypes.h>`, `_D_EXACT_NAMLEN`).
Iridium runs the IPA linker for its analysis only, with its own start
file first so that `main` is referenced, and compiles what IPA writes
itself.  On Linux the branch gives `iridium-irix-host`'s output at `-O0`
to `-O2`.

Two limits, for now:
- On MIPS the inliner and IPA inline no callee that has a try region
  (refusal reason 41).  The inliner's return value, a PREG with no home,
  live across an inlined try region's handler join, was not reloaded on
  the handler's path (Iridium's `h04-ftry` at `-O3`).
- On an IRIX host, IPA over more than one file stops with "Illegal DST
  idx" in its transformation phase; under Linux the same links pass.
  `ipa.so` no longer carries its own copy of `dwarf_DST_mem.cxx` (it
  needs `be.so`, which has it), but that did not fix it.  Iridium's
  driver refuses `-IPA` with more than one source file until the cause
  is found.
