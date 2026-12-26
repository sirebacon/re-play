/* The host room's own lights (a pay phone's red one). Its scripts draw them as see-through sprites straight into the
 * frame's draw list (PE's FieldFx_EmitScriptSpriteQuad), apart from the room's picture, so skipping that picture
 * leaves them shining through the imported room. They are taken out of the list. Main thread only. */
#ifndef PE_RE_HOST_SPRITES_H
#define PE_RE_HOST_SPRITES_H

struct RenderNativeTag;
/* `list`: a slot's ordering table of `count` entries (drawn from the last down). Returns the sprites taken out. */
int pe_re_host_sprites_drop(struct RenderNativeTag *list, int count);

#endif
