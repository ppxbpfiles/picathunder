#ifndef PICATHUNDER_PDF_READER_H
#define PICATHUNDER_PDF_READER_H

#include <stddef.h>
#include <stdint.h>
#include <wchar.h>

typedef struct PdfArchive PdfArchive;

/* Opens a PDF file from disk (Windows memory-mapped, thread-safe extraction). */
PdfArchive    *pdf_reader_open(const wchar_t *path);

/* Opens a PDF from a memory buffer. If take_ownership != 0, free()s data on close. */
PdfArchive    *pdf_reader_open_mem(const uint8_t *data, size_t size, int take_ownership);

void           pdf_reader_close(PdfArchive *pdf);
size_t         pdf_reader_count(const PdfArchive *pdf);
const wchar_t *pdf_reader_entry_name(const PdfArchive *pdf, size_t index);
uint64_t       pdf_reader_entry_size(const PdfArchive *pdf, size_t index);

/* Thread-safe extraction of page image (JPEG / JP2 / 24-bit BMP) into malloc'd buffer. */
int pdf_reader_extract(
    const PdfArchive *pdf,
    size_t index,
    size_t max_bytes,
    uint8_t **out_buf,
    size_t *out_size);

#endif /* PICATHUNDER_PDF_READER_H */
