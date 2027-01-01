/* A PE model's image in a room's mirror (runtime/pe_re_mirror.h): the player, and what is in her hand, drawn a
 * second time across the glass. The image is the model as it was posed and lit this frame: each face's packet is
 * copied out of the model's own buffer (which is left as it is), its corners are the model's posed vertices
 * reflected across the glass and seen by the room's camera, and its colours take the game's mirror tint. The
 * reflection turns the model inside out, so the faces kept are those wound the other way from PE's own draw, as
 * PE's mirrored models are (room_lib RoomEffect_ModelDraw). */
#ifndef PE_RE_MIRROR_PE1_H
#define PE_RE_MIRROR_PE1_H
#include <stddef.h>
#include <stdint.h>
#include "pe1/render_object.h"
#include "pe1/render_packets.h"

struct PeReMirror;

/* How the image is seen: the glass and its tint, a point of PE's world in the room, and a room point on the screen
 * (x, y and the ordering depth; 0: off it) */
typedef struct {
    const struct PeReMirror *glass;
    uint32_t tint;
    void (*to_room)(const double host[3], double room[3], void *user);
    int (*project)(const double room[3], double screen[3], void *user);
    void *user;
    int first_depth, last_depth;               /* the ordering entries the image may go in */
} PeReMirrorPe1View;

/* One model's image: its own packets for each of the two frame slots, and its projected corners */
typedef struct {
    uint8_t *packets[2];
    size_t size[2];
    double *corner;                            /* 3 a vertex: x, y, depth */
    uint8_t *seen;                             /* the vertex was posed and is on the screen */
    size_t corners;
} PeReMirrorPe1Image;

/* Links `object`'s image into `ordering` for frame slot `slot`. How many faces went in. */
int pe_re_mirror_pe1_draw(PeReMirrorPe1Image *image, const RenderObjectEntity *object, RenderNativeTag *ordering, int slot,
                          const PeReMirrorPe1View *view);
void pe_re_mirror_pe1_free(PeReMirrorPe1Image *image);
#endif
