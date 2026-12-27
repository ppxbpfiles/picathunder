#ifndef PICATHUNDER_ZIP_READER_H
#define PICATHUNDER_ZIP_READER_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stddef.h>
#include <stdint.h>

typedef struct ZipEntry {
    wchar_t  *path;
    uint64_t  local_hdr_offset;
    uint64_t  comp_size;
    uint64_t  uncomp_size;
    uint16_t  method;
    uint16_t  flags;
    int       is_dir;
    int       is_encrypted;
} ZipEntry;

typedef struct ZipArchive ZipArchive;

/* Opens a ZIP / CBZ file and parses its Central Directory. Thread-safe extraction. */
ZipArchive *zip_reader_open(const wchar_t *path);
void        zip_reader_close(ZipArchive *z);
size_t      zip_reader_count(const ZipArchive *z);
const ZipEntry *zip_reader_get(const ZipArchive *z, size_t index);
int         zip_reader_is_7z(const ZipArchive *z);
void        zip_reader_set_dll_dir(const wchar_t *dir);
void        zip_reader_set_extra_dir(const wchar_t *dir);

/* Thread-safe extraction (Store / Deflate) into newly malloc'd buffer. */
int zip_reader_extract(
    ZipArchive *z,
    size_t index,
    size_t max_bytes,
    uint8_t **out_buf,
    size_t *out_size);

#endif /* PICATHUNDER_ZIP_READER_H */
