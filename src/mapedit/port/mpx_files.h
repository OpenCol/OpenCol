/* mpx_files.h -- opencol: the editor's maps as .MPX files (mpx_files.c, src/port/mpx.h). */
#ifndef MAPEDIT_MPX_FILES_H
#define MAPEDIT_MPX_FILES_H

/* name (NAME.MP) as the .MP's bytes and its villages' .MPP text (NULL: none), from NAME.MPX, else
 * from NAME.MP and NAME.MPP: 0 and the buffers (mpx_files_free them), 1 when no file opens, 3
 * when the .MPX is one this OpenCol cannot read */
i16 mpx_files_load(char *name, u8 **mp, u32 *mp_len, char **mpp, u32 *mpp_len);
/* the layers of name's .MPX (an MpxLayers, src/port/mpx.h) for a w x h map: 1 when it has an .MPX
 * with layers (mpx_files_free_layers them), else 0 */
i16 mpx_files_layers(char *name, i16 w, i16 h, void *layers);
void mpx_files_free_layers(void *layers);
/* the map, with its villages' .MPP text (NULL: none), as name's .MPX: 0, or 1 when it is not written */
i16 mpx_files_save(char *name, i16 w, i16 h, u8 *terrain_plane, u8 *feature_plane, u8 *continent_plane,
                   char *villages, u32 villages_len, const void *layers);
void mpx_files_free(void *p);
/* why the last .MPX mpx_files_load refused (3) was refused, in words ("damaged", "made by a
 * newer OpenCol" ...: mpx_error) */
const char *mpx_files_why(void);

#endif
