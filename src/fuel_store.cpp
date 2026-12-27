// SPDX-License-Identifier: MPL-2.0
#include "fuel.hpp"
#include <errno.h>
#include <stdio.h>
#include <string.h>

namespace diesel {
namespace {
// Fixed width, no struct padding. The second half detects a torn record.
const size_t Words=18;
const uint32_t Magic=0x46554c01u;
bool nameFor(char *out,size_t cap,const char *folder,const char *file) {
    if (!folder || !*folder) return false;
    int n=snprintf(out,cap,"%s/%s",folder,file);
    return n>0 && size_t(n)<cap;
}
void encodeMark(uint32_t *dst,const Mark &m) {
    dst[0]=m.flags; dst[1]=m.metres; dst[2]=m.halfLitres;
    dst[3]=m.cycleMetres; dst[4]=m.cycleCl;
}
bool decodeMark(Mark &m,const uint32_t *a) {
    m=Mark{a[0],a[1],a[2],a[3],a[4]};
    if (!m.flags) return !(a[1]|a[2]|a[3]|a[4]);
    return m.usable() && !(m.flags&~15u) && (m.flags&3u)!=3 &&
        m.metres && m.metres<=3000000000u && (!(m.flags&WholeKm) || m.metres%1000==0) &&
        m.halfLitres<=3000000 && bool(m.halfLitres)==bool(m.flags&HalfLitres) &&
        m.cycleMetres<=2000000000u && m.cycleCl<=65534 &&
        ((m.flags&DpfPair) || !(m.cycleMetres|m.cycleCl));
}
bool decode(FuelBook &b,const uint32_t *a) {
    for (size_t i=0;i<Words;++i) if (a[i]!=~a[i+Words]) return false;
    if (a[0]!=Magic || a[1]>9999 || a[2]>=4 || (a[3] && a[3]!=4 && a[3]!=6) ||
        !decodeMark(b.fill,a+4) || !decodeMark(b.trip,a+9) ||
        bool(a[3])!=bool(b.fill.flags || b.trip.flags) ||
        a[14]>3000000000u || a[15]>150000000u || a[16]>1 || a[17]>1 ||
        (!a[16] && (a[14] || a[15] || a[17])) || (a[16] && (!b.fill.flags || a[14]<1000))) return false;
    b.cents=a[1]; b.currency=a[2]; b.cylinders=a[3];
    b.lastFill=Consumption{a[14],a[15],a[16]!=0,a[17]!=0};
    return true;
}
} // namespace

bool loadFuel(const char *folder,FuelBook &book) {
    char name[512];
    if (!nameFor(name,sizeof(name),folder,"fuel.bin")) return false;
    FILE *f=fopen(name,"rb");
    if (!f) {
        if (errno!=ENOENT) return false;
        book=FuelBook();
        return true;
    }
    uint32_t a[Words*2]={};
    const bool full=fread(a,1,sizeof(a),f)==sizeof(a) && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    FuelBook candidate={};
    if (!full || !decode(candidate,a)) return false;
    book=candidate;
    return true;
}

bool saveFuel(const char *folder,const FuelBook &book) {
    char name[512],tmp[512];
    if (!nameFor(name,sizeof(name),folder,"fuel.bin") ||
        !nameFor(tmp,sizeof(tmp),folder,"fuel.tmp")) return false;
    uint32_t a[Words*2]={Magic,book.cents,book.currency,book.cylinders};
    encodeMark(a+4,book.fill);
    encodeMark(a+9,book.trip);
    a[14]=book.lastFill.metres; a[15]=book.lastFill.centilitres;
    a[16]=book.lastFill.valid; a[17]=book.lastFill.coarse;
    for (size_t i=0;i<Words;++i) a[i+Words]=~a[i];
    FuelBook verified={};
    if (!decode(verified,a)) return false;
    FILE *f=fopen(tmp,"wb");
    if (!f) return false;
    bool ok=fwrite(a,1,sizeof(a),f)==sizeof(a);
    if (fclose(f)!=0) ok=false;
    if (ok && rename(tmp,name)==0) return true;
    remove(tmp);
    return false;
}
} // namespace diesel
