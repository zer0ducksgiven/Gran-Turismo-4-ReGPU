/* Vspec (src/hal/vspec.cpp, docs/VSPEC-PLAN.md): the port's own rules and table edits; everything here does nothing
 * unless gt4.ini vspec or GT4_VSPEC_TABLES asks for it. */
#ifndef GT4_VSPEC_H
#define GT4_VSPEC_H
#ifdef __cplusplus
extern "C" {
#endif
int gt4_vspec_on(void);
/* a table file has loaded: its size with the edits, or 0 to keep it; then copy puts it into a block of that size */
int gt4_vspec_table(const char *path, const void *data, int size);
void gt4_vspec_table_copy(void *to);
/* the key whose CARS/ (table 0) or RACES/ (35) file a row uses: its own, or for a row of ours the one it came from */
unsigned gt4_vspec_file_key(unsigned table, unsigned key);
#ifdef __cplusplus
}
#endif
#endif
