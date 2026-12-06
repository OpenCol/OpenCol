/* projection.h -- the tables moved out of the original's memory, and their projection into it
 * (docs/memory-plan.md).
 *
 * A moved table's truth is native: its rows in the port's own memory, all of them (NativeTable,
 * dgroup.h). The 1 MB keeps a projection: the original's entries, in the original's layout, at
 * the original's address, written there at the sync points, where the tests compare that memory
 * and where the original's machine code may run on it. Between two sync points nothing may read
 * or write the projection by address: a stored address inside it reaches the rows through the
 * address map (mem.h, mem_mapped), and OPENCOL_PROJECTION_TRAP poisons the projection so that
 * anything else shows.
 *
 * The sync points: port_load reads the projection (the program's initial bytes); port_run's start
 * takes what a test wrote since; port_checkpoint writes it before its callback and takes back what
 * the callback wrote by bytes; port_run's end writes it; a test that writes or reads the 1 MB by
 * bytes outside a checkpoint calls port_memory_changed or port_memory_sync. A pure draw keeps the
 * rows and gives them back (draw_check.h). Saving and loading need none: the save's stream is
 * written from the tables by name and read into them.
 *
 * The map's planes (step 8) are projected too. A map the original's memory holds has its four
 * planes in DOS blocks the game allocates (allocate_map_memory); their truth is four native planes,
 * each a native region (mem_region_projected), and the blocks keep the planes' bytes at the same
 * sync points, at the same addresses, which g_plane0..3, the plane ports' bits and the drawing's
 * g_cur_p0/p1/p3 keep. The four blocks are known by those pointers: whenever the game sets them
 * (set_plane_ports) and at every sync point the projection follows them, and a block DOS frees is
 * written back and left to the 1 MB. A bigger map's planes are native regions of their own, with no
 * projection. Either way the map's readers reach a byte natively (plane_byte, dgroup.h). */
#ifndef PORT_PROJECTION_H
#define PORT_PROJECTION_H
#include <stddef.h>
#include <stdint.h>

/* the address map for the data segment set now (mem_set_ds calls it) */
void projection_rebase(void);
/* the projection's 1994 address, as a linear address in the 1 MB, of a native byte inside a
 * moved table's original entries; false for any other pointer (the rows past them too) */
bool projection_address_of(const void *p, uint32_t *lin);
/* the projection read whole into the rows: the 1 MB is the truth there (port_load) */
void projection_read(void);
/* the rows' original entries written whole to their place in the 1 MB */
void projection_write(void);
/* the bytes of the projection that differ from what was last written there, taken into the rows:
 * what a test or the original's machine code wrote by bytes since */
void projection_take_changes(void);
/* the sync points of a run (run.cpp): its start, a checkpoint before and after its callback,
 * its end. With OPENCOL_PROJECTION_TRAP the projection is poisoned between them, and at each one
 * the poison must be intact, or the run stops naming the table. */
void projection_run_start(void);
void projection_checkpoint_before(void);
void projection_checkpoint_after(void);
void projection_run_end(void);
/* the rows' original entries of every moved table, kept and given back (a pure draw's,
 * draw_check.h; the rows past them are port_native_keep's), and hashed (the draw check) */
size_t projection_keep_size(void);
void projection_keep(uint8_t *kept);
void projection_give_back(const uint8_t *kept);
uint64_t projection_hash(uint64_t h);

/* the projection of the map's planes, for the four blocks g_plane0..3 point at now: started (their
 * bytes read into the native planes), moved, or kept as it is; pointers that are no DOS blocks of
 * the game's (a bigger map's regions, the editor's planes, none yet) leave it as it is */
void planes_rebase(void);
/* a native byte of a projected plane: its 1994 linear address (mem_far_of, mem_normalized) */
bool projection_plane_address_of(const void *p, uint32_t *lin);
/* the views plane_byte keeps (dgroup.h) made again at their next use: the planes' memory moved */
void planes_views_reset(void);

extern "C" {
/* DOS frees or resizes the block at seg (dos.cpp): a projected plane's block is written back first,
 * and the planes are the 1 MB's until the game allocates them again */
void projection_dos_block_changing(uint16_t seg);
/* the tests: the 1 MB was written by bytes while the game waits (a test's own writes, a state
 * loaded): the projections' changed bytes taken into the rows, and the square index built again
 * (units_moved) */
void port_memory_changed(void);
/* the tests: the projections written, so that the 1 MB shows the rows (after a call into the game
 * outside a checkpoint) */
void port_memory_sync(void);
}
#endif
