/*
 *  Retro-DOS, output of programs for TCC
 *
 *  Part of TCC for Retro-DOS, so under the same license: GNU Lesser General Public
 *  License, version 2 or (at your option) any later version, see COPYING.
 *
 *  Does what tools/program.ld does for the GNU linker. The file starts with the section
 *  .setup of crt0.o, which contains the header of the program. Code, constants and
 *  variables follow, and then the list of places with addresses. crt0.S adjusts them,
 *  because the program may be loaded at another address than 0x200000.
 */

#include "tcc.h"
#ifndef __RETRODOS__
# include <sys/stat.h>
#endif

#define RETRODOS_BASE 0x200000

/* Order of the sections in memory, 0 = not in the program */
enum { NOT_LOADED, IN_SETUP, IN_TEXT, IN_RODATA, IN_DATA, IN_INIT, IN_RELA, IN_BSS, IN_LAST };

static int retrodos_place(TCCState *s1, Section *s)
{
    if (!(s->sh_flags & SHF_ALLOC) || s->sh_type == SHT_NOTE || s->sh_type == SHT_RELX
        || s->sh_type == SHT_FINI_ARRAY || s->sh_type == SHT_PREINIT_ARRAY
        || !strncmp(s->name, ".eh_frame", 9))
        return NOT_LOADED;
    if (!strcmp(s->name, ".setup"))
        return IN_SETUP;
    if (!strcmp(s->name, ".retrodos.rela"))
        return IN_RELA;
    if (s == bss_section)
        return IN_LAST;             /* exists always, so the symbols can refer to it */
    if (s->sh_type == SHT_NOBITS)
        return IN_BSS;
    if (!strncmp(s->name, ".init_array", 11))
        return IN_INIT;
    if (s->sh_flags & SHF_EXECINSTR)
        return IN_TEXT;
    return s->sh_flags & SHF_WRITE ? IN_DATA : IN_RODATA;
}

/* Should a come before b? Constructors with a priority: .init_array.00100 */
static int retrodos_before(TCCState *s1, Section *a, Section *b)
{
    int pa = retrodos_place(s1, a), pb = retrodos_place(s1, b);
    if (pa != pb)
        return pa < pb;
    if (pa == IN_INIT && strcmp(a->name, b->name)) {
        if (!a->name[11] || !b->name[11])
            return a->name[11] != 0;
        return strcmp(a->name, b->name) < 0;
    }
    return a->sh_num < b->sh_num;
}

/* Call this twice: first to count, list = NULL, then to write the list */
static int retrodos_addresses(TCCState *s1, ElfW_Rel *list)
{
    int i, n = 0;
    for (i = 1; i < s1->nb_sections; i++) {
        Section *s = s1->sections[i], *sr = s->reloc;
        ElfW_Rel *rel;
        if (!sr || !retrodos_place(s1, s))
            continue;
        for_each_elem(sr, 0, rel, ElfW_Rel) {
            ElfW(Sym) *sym = &((ElfW(Sym) *)symtab_section->data)[ELFW(R_SYM)(rel->r_info)];
            int type = ELFW(R_TYPE)(rel->r_info);
            if (sym->st_shndx == SHN_UNDEF || sym->st_shndx == SHN_ABS)
                continue;           /* weak and missing, or only a number */
            if (type == R_AARCH64_ABS32)
                return tcc_error_noabort("an address does not fit into 32 bits (section %s)",
                                         s->name);
            if (type != R_AARCH64_ABS64 && type != R_AARCH64_GLOB_DAT)
                continue;
            if (list) {
                list[n].r_offset = s->sh_addr + rel->r_offset;
                list[n].r_info   = ELFW(R_INFO)(0, R_AARCH64_RELATIVE);
                list[n].r_addend = read64le(s->data + rel->r_offset);
            }
            n++;
        }
    }
    return n;
}

static int retrodos_write(TCCState *s1, const char *filename, Section **order, int count)
{
    static const char zeros[16];
    addr_t at = RETRODOS_BASE;
    int i, ok = 1;
    FILE *f;

    unlink(filename);
    f = fopen(filename, "wb");
    if (!f)
        return tcc_error_noabort("could not write '%s': %s", filename, strerror(errno));
    if (s1->verbose)
        printf("<- %s\n", filename);
    for (i = 0; i < count; i++) {
        Section *s = order[i];
        if (s->sh_type == SHT_NOBITS)
            continue;
        while (at < s->sh_addr) {
            size_t n = s->sh_addr - at < sizeof zeros ? s->sh_addr - at : sizeof zeros;
            ok &= fwrite(zeros, 1, n, f) == n;
            at += n;
        }
        ok &= fwrite(s->data, 1, s->data_offset, f) == s->data_offset;
        at += s->data_offset;
    }
    if (fclose(f) != 0 || !ok) {
        unlink(filename);           /* better none than half a program */
        return tcc_error_noabort("could not write '%s', is the disk full?", filename);
    }
#ifndef __RETRODOS__
    chmod(filename, 0777);
#endif
    return 0;
}

static int retrodos_output_file(TCCState *s1, const char *filename)
{
    Section **order, *rela, *init_first = NULL, *init_last = NULL, *bss_first = NULL;
    int i, j, count = 0, addresses, ret = -1;
    addr_t addr = RETRODOS_BASE;

    if (s1->output_type != TCC_OUTPUT_EXE)
        return tcc_error_noabort("there are no shared libraries, use 'tcc -ar'");

    tcc_add_runtime(s1);
    if (!s1->nostdlib)
        tcc_add_library(s1, "c");           /* libtcc1.a may need more of it */
    resolve_common_syms(s1);
    if (s1->nb_errors)
        return -1;
    build_got_entries(s1, 0);
    find_section(s1, ".init_array");        /* creates it if there is none */
    have_section(s1, ".init_array")->sh_flags = SHF_ALLOC | SHF_WRITE;
    rela = new_section(s1, ".retrodos.rela", SHT_PROGBITS, SHF_ALLOC);
    rela->sh_addralign = 16;
    /* The header says where the file ends, and the variables behind it start at a multiple
       of 16. So nothing is missing in the file */
    bss_section->sh_addralign = 16;

    order = tcc_malloc(s1->nb_sections * sizeof *order);
    for (i = 1; i < s1->nb_sections; i++) {
        Section *s = s1->sections[i];
        if (!retrodos_place(s1, s))
            continue;
        if (s->sh_flags & SHF_TLS) {
            tcc_error_noabort("there are no threads, so no thread-local variables");
            goto the_end;
        }
        for (j = count++; j > 0 && retrodos_before(s1, s, order[j - 1]); j--)
            order[j] = order[j - 1];
        order[j] = s;
    }
    if (strcmp(order[0]->name, ".setup") && !s1->nostdlib) {
        tcc_error_noabort("crt0.o is damaged, it has no section .setup");
        goto the_end;
    }

    addresses = retrodos_addresses(s1, NULL);
    if (addresses < 0)
        goto the_end;
    if (addresses)
        section_ptr_add(rela, addresses * sizeof(ElfW_Rel));

    for (i = 0; i < count; i++) {
        Section *s = order[i];
        int place = retrodos_place(s1, s);
        addr_t align = s->sh_addralign > 1 ? s->sh_addralign : 1;
        addr = (addr + align - 1) & -align;
        s->sh_addr = addr;
        if (place == IN_LAST)               /* crt0.S clears 8 bytes at a time */
            s->data_offset += -(addr + s->data_offset) & 15;
        s->sh_size = s->data_offset;
        addr += s->data_offset;
        if (place == IN_INIT) {
            if (!init_first) init_first = s;
            init_last = s;
        }
        if (place >= IN_BSS && !bss_first)
            bss_first = s;
    }

    set_global_sym(s1, "__init_start", init_first, 0);
    set_global_sym(s1, "__init_end",   init_last, -1);
    set_global_sym(s1, "__rela_start", rela, 0);
    set_global_sym(s1, "__rela_end",   rela, -1);
    set_global_sym(s1, "__bss_start",  bss_first, 0);
    set_global_sym(s1, "__bss_end",    bss_section, -1);

    relocate_syms(s1, s1->symtab, 0);
    if (s1->nb_errors)
        goto the_end;
    relocate_sections(s1);
    if (s1->nb_errors)
        goto the_end;
    retrodos_addresses(s1, (ElfW_Rel *)rela->data);
    ret = retrodos_write(s1, filename, order, count);
the_end:
    tcc_free(order);
    return ret;
}
