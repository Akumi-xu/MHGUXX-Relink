#pragma once
#include <stdbool.h>
#include <stddef.h>
typedef void (*Emit)(void *, int, const char *, const char *, const char *, int);
#ifdef __cplusplus
extern "C" {
#endif
bool bind_host(char *error, size_t capacity);
bool can_extend_rows(void);
int scan_size(int *given);
const unsigned char *scan_info(int index);
bool can_label_rows(void);
const char *row_source(const unsigned char *row);
void queue_search(const char *address);
void apply_search(void);
const char *search_label(void);
void detach_host(void);
void open_list(const char *title, void (*draw)(Emit,void *), void (*activate)(int));
int select_room(const char *address, const char *nick);
int status(char *address, size_t n, char *error, size_t cap, char *name, size_t size);
#ifdef __cplusplus
}
#endif
