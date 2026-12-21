#include <elf.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static int is_too_new_ver(const char *v) {
    int a = 0, b = 0, c = 0;
    if (sscanf(v, "GLIBC_%d.%d.%d", &a, &b, &c) >= 2 || sscanf(v, "GLIBC_%d.%d", &a, &b) == 2) {
        return a > 2 || (a == 2 && b > 35);
    }
    if (sscanf(v, "GLIBCXX_%d.%d.%d", &a, &b, &c) == 3) {
        return a > 3 || (a == 3 && (b > 4 || (b == 4 && c > 30)));
    }
    if (sscanf(v, "CXXABI_%d.%d.%d", &a, &b, &c) == 3) {
        return a > 1 || (a == 1 && (b > 3 || (b == 3 && c > 13)));
    }
    return 0;
}

static int is_allowed_compat_sym(const char *name) {
    if (strcmp(name, "fmod") == 0 || strcmp(name, "fmodf") == 0 || strcmp(name, "fmodl") == 0) return 1;
    if (strncmp(name, "__isoc23_", 9) == 0) return 1;
    if (strncmp(name, "arc4random", 10) == 0) return 1;
    if (strcmp(name, "_ZSt21ios_base_library_initv") == 0) return 1;
    if (strcmp(name, "_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE15_M_replace_coldEPcmPKcmm") == 0) return 1;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    int fd = open(argv[1], O_RDWR);
    if (fd < 0) { perror(argv[1]); return 1; }
    struct stat st;
    if (fstat(fd, &st) != 0) { perror("fstat"); close(fd); return 1; }
    if ((size_t)st.st_size < sizeof(Elf64_Ehdr)) { close(fd); return 0; }

    uint8_t *base = mmap(NULL, (size_t)st.st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (base == MAP_FAILED) { perror("mmap"); close(fd); return 1; }

    if (memcmp(base, ELFMAG, SELFMAG) != 0 || base[EI_CLASS] != ELFCLASS64) {
        munmap(base, (size_t)st.st_size);
        close(fd);
        return 0;
    }

    Elf64_Ehdr *eh = (Elf64_Ehdr *)base;
    if (eh->e_type != ET_EXEC && eh->e_type != ET_DYN) {
        munmap(base, (size_t)st.st_size);
        close(fd);
        return 0;
    }
    Elf64_Shdr *sh = (Elf64_Shdr *)(base + eh->e_shoff);
    Elf64_Shdr *dynsym_sh = NULL, *dynstr_sh = NULL, *versym_sh = NULL, *verneed_sh = NULL, *dynamic_sh = NULL;

    for (int i = 0; i < eh->e_shnum; ++i) {
        if (sh[i].sh_type == SHT_DYNSYM) {
            dynsym_sh = &sh[i];
            if (sh[i].sh_link < eh->e_shnum) dynstr_sh = &sh[sh[i].sh_link];
        } else if (sh[i].sh_type == SHT_GNU_versym) {
            versym_sh = &sh[i];
        } else if (sh[i].sh_type == SHT_GNU_verneed) {
            verneed_sh = &sh[i];
        } else if (sh[i].sh_type == SHT_DYNAMIC) {
            dynamic_sh = &sh[i];
        }
    }

    if (!dynsym_sh || !dynstr_sh || !versym_sh || !verneed_sh) {
        munmap(base, (size_t)st.st_size);
        close(fd);
        return 0;
    }

    const char *dynstr = (const char *)(base + dynstr_sh->sh_offset);
    size_t dynstr_sz = dynstr_sh->sh_size;
    Elf64_Sym *syms = (Elf64_Sym *)(base + dynsym_sh->sh_offset);
    size_t nsyms = dynsym_sh->sh_size / sizeof(Elf64_Sym);
    Elf64_Half *versym = (Elf64_Half *)(base + versym_sh->sh_offset);

    uint8_t bad_idx[65536];
    memset(bad_idx, 0, sizeof(bad_idx));
    int has_bad = 0;

    uint8_t *vn_start = base + verneed_sh->sh_offset;
    size_t vn_sz = verneed_sh->sh_size;
    size_t vn_pos = 0;
    for (Elf64_Word n = 0; n < verneed_sh->sh_info && vn_pos + sizeof(Elf64_Verneed) <= vn_sz; ++n) {
        Elf64_Verneed *vn = (Elf64_Verneed *)(vn_start + vn_pos);
        size_t aux_pos = vn_pos + vn->vn_aux;
        for (Elf64_Half a = 0; a < vn->vn_cnt && aux_pos + sizeof(Elf64_Vernaux) <= vn_sz; ++a) {
            Elf64_Vernaux *aux = (Elf64_Vernaux *)(vn_start + aux_pos);
            if (aux->vna_name < dynstr_sz) {
                const char *vname = dynstr + aux->vna_name;
                if (is_too_new_ver(vname)) {
                    Elf64_Half idx = aux->vna_other & 0x7fff;
                    bad_idx[idx] = 1;
                    has_bad = 1;
                }
            }
            if (aux->vna_next == 0) break;
            aux_pos += aux->vna_next;
        }
        if (vn->vn_next == 0) break;
        vn_pos += vn->vn_next;
    }

    if (!has_bad) {
        munmap(base, (size_t)st.st_size);
        close(fd);
        return 0;
    }

    for (size_t i = 0; i < nsyms; ++i) {
        if (syms[i].st_shndx != SHN_UNDEF) continue;
        Elf64_Half idx = versym[i] & 0x7fff;
        if (!bad_idx[idx]) continue;
        const char *sname = (syms[i].st_name < dynstr_sz) ? (dynstr + syms[i].st_name) : "";
        if (!is_allowed_compat_sym(sname)) {
            fprintf(stderr, "❌ Unhandled newer glibc/GLIBCXX symbol in %s: %s\n", argv[1], sname);
            munmap(base, (size_t)st.st_size);
            close(fd);
            return 1;
        }
        versym[i] = 1;
    }

    uint8_t *rebuilt = (uint8_t *)calloc(1, vn_sz);
    if (!rebuilt) { munmap(base, (size_t)st.st_size); close(fd); return 1; }

    size_t out_pos = 0;
    Elf64_Word kept_vn_cnt = 0;
    Elf64_Verneed *prev_out_vn = NULL;

    vn_pos = 0;
    for (Elf64_Word n = 0; n < verneed_sh->sh_info && vn_pos + sizeof(Elf64_Verneed) <= vn_sz; ++n) {
        Elf64_Verneed *vn = (Elf64_Verneed *)(vn_start + vn_pos);
        Elf64_Verneed *out_vn = (Elf64_Verneed *)(rebuilt + out_pos);
        size_t aux_write = out_pos + sizeof(Elf64_Verneed);
        Elf64_Half kept_aux = 0;
        Elf64_Vernaux *prev_out_aux = NULL;

        size_t aux_pos = vn_pos + vn->vn_aux;
        for (Elf64_Half a = 0; a < vn->vn_cnt && aux_pos + sizeof(Elf64_Vernaux) <= vn_sz; ++a) {
            Elf64_Vernaux *aux = (Elf64_Vernaux *)(vn_start + aux_pos);
            Elf64_Half idx = aux->vna_other & 0x7fff;
            if (!bad_idx[idx]) {
                Elf64_Vernaux *dst = (Elf64_Vernaux *)(rebuilt + aux_write);
                *dst = *aux;
                dst->vna_next = 0;
                if (prev_out_aux) {
                    prev_out_aux->vna_next = (Elf64_Word)((uint8_t *)dst - (uint8_t *)prev_out_aux);
                }
                prev_out_aux = dst;
                aux_write += sizeof(Elf64_Vernaux);
                kept_aux++;
            }
            if (aux->vna_next == 0) break;
            aux_pos += aux->vna_next;
        }

        if (kept_aux > 0) {
            *out_vn = *vn;
            out_vn->vn_cnt = kept_aux;
            out_vn->vn_aux = (Elf64_Word)sizeof(Elf64_Verneed);
            out_vn->vn_next = 0;
            if (prev_out_vn) {
                prev_out_vn->vn_next = (Elf64_Word)((uint8_t *)out_vn - (uint8_t *)prev_out_vn);
            }
            prev_out_vn = out_vn;
            out_pos = aux_write;
            kept_vn_cnt++;
        }

        if (vn->vn_next == 0) break;
        vn_pos += vn->vn_next;
    }

    memcpy(vn_start, rebuilt, vn_sz);
    free(rebuilt);
    verneed_sh->sh_info = kept_vn_cnt;

    if (dynamic_sh) {
        Elf64_Dyn *dyn = (Elf64_Dyn *)(base + dynamic_sh->sh_offset);
        size_t ndyn = dynamic_sh->sh_size / sizeof(Elf64_Dyn);
        if (kept_vn_cnt > 0) {
            for (size_t i = 0; i < ndyn && dyn[i].d_tag != DT_NULL; ++i) {
                if (dyn[i].d_tag == DT_VERNEEDNUM) {
                    dyn[i].d_un.d_val = kept_vn_cnt;
                }
            }
        } else {
            size_t w = 0;
            for (size_t i = 0; i < ndyn && dyn[i].d_tag != DT_NULL; ++i) {
                if (dyn[i].d_tag == DT_VERNEED || dyn[i].d_tag == DT_VERNEEDNUM) continue;
                dyn[w++] = dyn[i];
            }
            while (w < ndyn) {
                dyn[w].d_tag = DT_NULL;
                dyn[w].d_un.d_val = 0;
                w++;
            }
        }
    }

    msync(base, (size_t)st.st_size, MS_SYNC);
    munmap(base, (size_t)st.st_size);
    close(fd);
    return 0;
}
