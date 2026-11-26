#include "pe.h"
#include "arc.h"
#include "ofw.h"
#include "runtime.h"

#define IMAGE_DOS_SIGNATURE 0x5A4D
#define IMAGE_NT_SIGNATURE  0x00004550
#define IMAGE_FILE_MACHINE_POWERPC 0x01F0
#define IMAGE_NT_OPTIONAL_HDR32_MAGIC 0x10B
#define IMAGE_REL_BASED_HIGHLOW 3
#define IMAGE_REL_BASED_ABSOLUTE 0

typedef struct { uint16_t e_magic; uint16_t e_cblp,e_cp,e_crlc,e_cparhdr,e_minalloc,e_maxalloc,e_ss,e_sp,e_csum,e_ip,e_cs,e_lfarlc,e_ovno; uint16_t e_res[4]; uint16_t e_oemid,e_oeminfo,e_res2[10]; int32_t e_lfanew; } __attribute__((packed)) DOS_HDR;
typedef struct { uint16_t Machine; uint16_t NumberOfSections; uint32_t TimeDateStamp; uint32_t PtrSym; uint32_t NumSym; uint16_t SizeOfOptHdr; uint16_t Characteristics; } __attribute__((packed)) FILE_HDR;
typedef struct { uint16_t Magic; uint8_t MajorLinker,MinorLinker; uint32_t SizeOfCode,SizeOfInit,SizeOfUninit,EntryPoint,BaseOfCode,BaseOfData,ImageBase; uint32_t SectionAlign,FileAlign; uint16_t MajorOS,MinorOS,MajorImg,MinorImg,MajorSub,MinorSub; uint16_t Win32VerLo,Win32VerHi; uint32_t SizeOfImage,SizeOfHeaders,CheckSum; uint16_t Subsystem,DllChars; uint32_t StackReserve,StackCommit,HeapReserve,HeapCommit,LoaderFlags,NumRva; struct { uint32_t Va,Size; } DataDir[16]; } __attribute__((packed)) OPT_HDR32;
typedef struct { char Name[8]; uint32_t VirtSize,Va,RawSize,RawPtr,RelPtr,LinePtr; uint16_t NumRel,NumLine; uint32_t Chars; } __attribute__((packed)) SEC_HDR;

static uint16_t rd16(const void *p) { const uint8_t *b=p; return (uint16_t)(b[0] | (b[1]<<8)); }
static uint32_t rd32(const void *p) { const uint8_t *b=p; return (uint32_t)b[0] | ((uint32_t)b[1]<<8) | ((uint32_t)b[2]<<16) | ((uint32_t)b[3]<<24); }

int pe_load(uint32_t fileId, PE_LOAD_INFO *info) {
    if (!info) return -1;
    memset(info, 0, sizeof(*info));

    uint8_t hdrbuf[512];
    uint32_t got = 0;
    uint64_t pos0 = 0;
    arc_seek(fileId, &pos0, 0);
    if (arc_read(fileId, hdrbuf, sizeof(hdrbuf), &got) != ArcSuccess || got < sizeof(DOS_HDR)) return -1;
    DOS_HDR *dos = (DOS_HDR *)hdrbuf;
    if (rd16(&dos->e_magic) != IMAGE_DOS_SIGNATURE) return -1;
    uint32_t nt_off = rd32(&dos->e_lfanew);
    if (nt_off > 4096) return -1;

    uint8_t nthdr[512];
    uint64_t npos = nt_off;
    arc_seek(fileId, &npos, 0);
    if (arc_read(fileId, nthdr, sizeof(nthdr), &got) != ArcSuccess || got < 4 + sizeof(FILE_HDR)) return -1;
    if (rd32(nthdr) != IMAGE_NT_SIGNATURE) return -1;
    FILE_HDR *fh = (FILE_HDR *)(nthdr + 4);
    uint16_t machine = rd16(&fh->Machine);
    uint16_t nsec = rd16(&fh->NumberOfSections);
    uint16_t optsz = rd16(&fh->SizeOfOptHdr);
    if (machine != IMAGE_FILE_MACHINE_POWERPC) {
        kprintf("PE: unexpected machine 0x%x (expected PowerPC 0x1F0)\n", machine);
        /* continue anyway - some LiberNT builds may vary */
    }
    if (optsz < sizeof(OPT_HDR32)) return -1;
    OPT_HDR32 *oh = (OPT_HDR32 *)(nthdr + 4 + sizeof(FILE_HDR));
    if (rd16(&oh->Magic) != IMAGE_NT_OPTIONAL_HDR32_MAGIC) return -1;

    uint32_t image_base = rd32(&oh->ImageBase);
    uint32_t image_size = rd32(&oh->SizeOfImage);
    uint32_t entry_rva = rd32(&oh->EntryPoint);
    uint32_t headers_size = rd32(&oh->SizeOfHeaders);

    /* Allocate image memory */
    void *img = ofw_claim((void *)(uintptr_t)image_base, image_size, 0x1000);
    if (!img) img = ofw_claim(NULL, image_size, 0x1000);
    if (!img) { kprintf("PE: cannot allocate %u bytes\n", image_size); return -1; }
    memset(img, 0, image_size);

    /* Read headers */
    pos0 = 0; arc_seek(fileId, &pos0, 0);
    arc_read(fileId, img, headers_size, &got);

    /* Load sections */
    uint8_t *secbase = (uint8_t *)oh + optsz;
    for (uint16_t i = 0; i < nsec; i++) {
        SEC_HDR *sh = (SEC_HDR *)(secbase + i * sizeof(SEC_HDR));
        uint32_t va = rd32(&sh->Va);
        uint32_t rawsz = rd32(&sh->RawSize);
        uint32_t rawptr = rd32(&sh->RawPtr);
        uint32_t vsz = rd32(&sh->VirtSize);
        if (vsz < rawsz) vsz = rawsz;
        if (va + vsz > image_size) continue;
        if (rawsz > 0) {
            uint64_t spos = rawptr;
            arc_seek(fileId, &spos, 0);
            uint32_t remaining = rawsz;
            uint8_t *dst = (uint8_t *)img + va;
            while (remaining > 0) {
                uint32_t chunk = remaining > 4096 ? 4096 : remaining;
                uint32_t cg = 0;
                if (arc_read(fileId, dst, chunk, &cg) != ArcSuccess || cg == 0) break;
                dst += cg; remaining -= cg;
            }
        }
    }

    /* Base relocations */
    uint32_t reloc_va = rd32(&oh->DataDir[5].Va);
    uint32_t reloc_sz = rd32(&oh->DataDir[5].Size);
    uint32_t delta = (uint32_t)(uintptr_t)img - image_base;
    if (reloc_va && reloc_sz && delta) {
        uint8_t *rel = (uint8_t *)img + reloc_va;
        uint8_t *rel_end = rel + reloc_sz;
        while (rel + 8 <= rel_end) {
            uint32_t page_va = rd32(rel);
            uint32_t block_sz = rd32(rel + 4);
            if (block_sz < 8) break;
            uint16_t *entry = (uint16_t *)(rel + 8);
            uint32_t count = (block_sz - 8) / 2;
            for (uint32_t i = 0; i < count; i++) {
                uint16_t e = rd16(&entry[i]);
                uint16_t type = e >> 12;
                uint16_t off = e & 0xFFF;
                if (type == IMAGE_REL_BASED_HIGHLOW) {
                    uint32_t *p32 = (uint32_t *)((uint8_t *)img + page_va + off);
                    *p32 = rd32(p32) + delta;
                }
            }
            rel += block_sz;
        }
    }

    info->entry_point = (uint32_t)(uintptr_t)img + entry_rva;
    info->image_base = (uint32_t)(uintptr_t)img;
    info->image_size = image_size;
    kprintf("PE: loaded at 0x%x entry 0x%x size 0x%x\n", info->image_base, info->entry_point, info->image_size);
    return 0;
}

int pe_load_from_path(const char *arc_path, PE_LOAD_INFO *info) {
    uint32_t fid = 0;
    if (arc_open(arc_path, ArcOpenReadOnly, &fid) != ArcSuccess) {
        kprintf("PE: cannot open %s\n", arc_path);
        return -1;
    }
    int r = pe_load(fid, info);
    arc_close(fid);
    return r;
}
