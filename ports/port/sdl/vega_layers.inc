/* PL08 stores the blade and mask separately. Two occurrences of the same
   body can have different hands. Resolve the layers per frame, then share
   the resulting pictures across animations, players and palette swaps. */
int vega_frame_layers(const FighterSrc* s, size_t frame, int layers[2]) {
    if (!s || !s->tbl || !s->hit || !layers || s->tbl_size < 20 || s->hit_size < 36 ||
        !span_ok(s->tbl_size, frame, FRAME_SIZE)) return -1;
    const uint8_t* t = s->tbl;
    const uint8_t* h = s->hit;
    size_t extra = r32(h + 32), group = r32(t + 16);
    if (!span_ok(s->hit_size, extra, 8) || !span_ok(s->tbl_size, group, 8)) return -1;
    size_t pairs = r32(h + extra + 4);
    unsigned index = (unsigned)t[frame + 18] << 8 | t[frame + 19];
    if (!span_ok(s->hit_size, pairs, (index + 1) * 4)) return -1;
    for (unsigned k = 0; k < 2; k++) {
        unsigned part = r16(h + pairs + index * 4 + k * 2);
        size_t tab = r32(t + group + k * 4);
        if (part >= 512 || !span_ok(s->tbl_size, tab, (part + 1) * 4)) return -1;
        size_t off = r32(t + tab + part * 4);
        if (!off || !span_ok(s->tbl_size, off, 8)) return -1;
        layers[k] = (int16_t)r16(t + off + 4);
        if (layers[k] < -1 || layers[k] >= VEGA_FIRST_POSE) return -1;
    }
    return 0;
}

/* A shifted pose draws all three layers that many source units forward. */
static int vega_shifted_pose(Ctx* c, int body, size_t frame, int shift) {
    VegaParts* vg = c->vega;
    int parts[2];
    if (body < 0 || body >= c->nspr || vega_frame_layers(c->s, frame, parts))
        return fail(c, "invalid body or equipment in PL08 frame %zu", frame);
    int i;
    for (i = 0; i < vg->count; i++) {
        const int* p = vg->pose[i];
        if (p[0] == body && p[1] == parts[0] && p[2] == parts[1] && p[3] == shift) break;
    }
    if (i == vg->count) {
        if (i >= VG_POSES) return fail(c, "too many PL08 poses");
        vg->pose[i][0] = body;
        vg->pose[i][1] = parts[0];
        vg->pose[i][2] = parts[1];
        vg->pose[i][3] = shift;
        vg->count++;
    }
    return c->nspr + i * VEGA_VARIANTS;
}

static int vega_pose(Ctx* c, int body, size_t frame) { return vega_shifted_pose(c, body, frame, 0); }

/* Keep native sprite lists so that the shadow, trails, zoom and rotations
   use the exact same layer positions as the fighter. Each layer's first
   cell is relative to the origin, all other cells to the preceding cell. */
static int vega_sprites(Ctx* c, uint8_t* d, size_t room, size_t* used) {
    VegaParts* vg = c->vega;
    size_t first = c->nspr * 4u, add = vg->count * VEGA_VARIANTS * 4u;
    if (c->nspr != VEGA_FIRST_POSE || !span_ok(room, *used, add))
        return fail(c, "invalid PL08 sprite directory");
    memmove(d + first + add, d + first, *used - first);
    for (size_t k = 0; k < first; k += 4) w32(d + k, r32(d + k) + (uint32_t)add);
    *used += add;
    for (int i = 0; i < vg->count; i++) {
        const int* pose = vg->pose[i];
        for (int state = 0; state < VEGA_VARIANTS; state++) {
            size_t entry = first + (i * VEGA_VARIANTS + state) * 4;
            if (!pose[3] && (pose[1] < 0 || (state & VEGA_NO_CLAW)) && (pose[2] < 0 || (state & VEGA_NO_MASK))) {
                w32(d + entry, r32(d + pose[0] * 4));
                continue;
            }
            size_t at = *used;
            if (!span_ok(room, at, 2)) return fail(c, "PL08 sprites do not fit");
            w32(d + entry, (uint32_t)at);
            *used += 2;
            int x = 0, y = 0, count = 0;
            /* sprite_put increments depth for each tile. Put equipment in front. */
            for (int jlayer = 0; jlayer < 3; jlayer++) {
                const int layer = (jlayer + 1) % 3;
                if (pose[layer] < 0 || (layer & state)) continue;
                const uint8_t* src = d + r32(d + pose[layer] * 4);
                unsigned n = r16(src);
                if (n > 64 || count + n > 64 || !span_ok(room, *used, n * 8))
                    return fail(c, "PL08 pose %d is too large", i);
                for (unsigned j = 0; j < n; j++) {
                    const uint8_t* p = src + 2 + j * 8;
                    int dx = j ? (int16_t)r16(p) : (int16_t)r16(p) + pose[3] - x;
                    int dy = (int16_t)r16(p + 2) - (j ? 0 : y);
                    if (dx < -32768 || dx > 32767 || dy < -32768 || dy > 32767)
                        return fail(c, "PL08 layer outside sprite range");
                    w16(d + *used, (unsigned)dx);
                    w16(d + *used + 2, (unsigned)dy);
                    memcpy(d + *used + 4, p + 4, 4);
                    *used += 8;
                    x += dx;
                    y += dy;
                }
                count += (int)n;
            }
            w16(d + at, (unsigned)count);
        }
    }
    c->nspr += vg->count * VEGA_VARIANTS;
    return 0;
}
