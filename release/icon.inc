// SPDX-License-Identifier: MPL-2.0
// Original Bimmer Diesel artwork by CRVGARAGE, rendered by tools/frames.cpp.
void icon(uint32_t *pixels) {
    Canvas c={pixels,256,256};
    c.gradient(0,0,256,256,0x162f46,0x060c14);
    for (int i=0; i<=40; ++i) {
        float a=140+i*6.5f, dx=sine(90+a), dy=sine(a);
        c.line(128+dx*91,130+dy*91,128+dx*105,130+dy*105,6.7f,
               i<30 ? mix(0x167eea,0x6be6ff,8*i) : 0x364c60);
    }
    brand(c,128,124,3.55f);
    c.text(128,217,33,White,"DIESEL",Center,true);
}
