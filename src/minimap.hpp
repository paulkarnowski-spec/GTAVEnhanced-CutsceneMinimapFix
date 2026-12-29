// Port of ThirteenAG's GTAV.FusionFix minimap heading fix (Minimap.ixx) to GTAV Enhanced, GPL-3.0.
// The game keeps the minimap heading in whole degrees, so slow turns move in steps. The field keeps a float instead,
// and every piece of drawing code that reads it is changed to take a float.
#pragma once
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include "minimap_signatures.hpp"

namespace Minimap {
struct Data { float degreesPerRadian; float camera; float heading; uint8_t follows; };
struct Patch { uint8_t* at; uint8_t bytes[16]; int len; };
struct Plan { Patch patch[SiteCount]; int count; };

static void __attribute__((ms_abi)) StoreHeading(int32_t* field, int32_t degrees, int32_t* previous, Data* d) {
    *previous = degrees;   // the replaced instruction: the game's own "last heading" stays a whole number
    const bool follows = d->follows;
    d->follows = 0;
    if (follows && degrees == int(d->camera)) d->heading = d->camera;
    else if (!follows || degrees != int(d->heading)) d->heading = float(degrees);
    std::memcpy(field, &d->heading, 4);
}

struct Code {
    uint8_t* p;
    void b(std::initializer_list<uint8_t> l) { for (auto c : l) *p++ = c; }
    void imm(const void* v) { std::memcpy(p, &v, 8); p += 8; }
    // instruction ending in a rip-relative operand; 'after' is the number of bytes following the displacement
    void rip(std::initializer_list<uint8_t> l, const void* target, int after = 0) {
        b(l);
        int32_t d = int32_t(static_cast<const uint8_t*>(target) - (p + 4 + after));
        std::memcpy(p, &d, 4); p += 4;
    }
    void jump(const uint8_t* to) { b({0xFF,0x25,0,0,0,0}); imm(to); }
};

static uint8_t* RipTarget(uint8_t* instruction, int dispAt, int length) {
    int32_t d; std::memcpy(&d, instruction + dispAt, 4);
    return instruction + length + d;
}

// found[] holds the address of each patched instruction; cave is writable, executable memory within 2 GB of them.
// Only fills in the plan, nothing in the game is changed here.
inline bool Prepare(uint8_t* const found[SiteCount], uint8_t* cave, Plan& plan) {
    // every direct reader must point at the same field, or the signatures matched something else
    uint8_t* field = RipTarget(found[Negate], 3, 7);
    if (RipTarget(found[Area], 5, 9) != field) return false;

    Data* data = reinterpret_cast<Data*>(cave);
    data->degreesPerRadian = *reinterpret_cast<float*>(RipTarget(found[CamA], 4, 8));
    data->camera = data->heading = 0; data->follows = 0;
    Code c{cave + 64};
    plan.count = 0;

    auto bytes = [&](uint8_t* at, std::initializer_list<uint8_t> l) {
        Patch& q = plan.patch[plan.count++];
        q.at = at; q.len = 0;
        for (auto v : l) q.bytes[q.len++] = v;
    };
    auto hook = [&](uint8_t* at, int len, uint8_t* stub) {
        Patch& q = plan.patch[plan.count++];
        q.at = at; q.len = len;
        std::memset(q.bytes, 0x90, sizeof(q.bytes));
        q.bytes[0] = 0xE9;
        int32_t d = int32_t(stub - (at + 5));
        std::memcpy(q.bytes + 1, &d, 4);
    };

    for (int i : {CamA, CamB}) {   // mulss xmm0, degrees; cvttss2si ebp, xmm0 - also remember the fraction
        uint8_t* stub = c.p;
        c.rip({0xF3,0x0F,0x59,0x05}, &data->degreesPerRadian);
        c.rip({0xF3,0x0F,0x11,0x05}, &data->camera);
        c.rip({0xC6,0x05}, &data->follows, 1); c.b({0x01});
        c.b({0xF3,0x0F,0x2C,0xE8});
        c.jump(found[i] + 12);
        hook(found[i], 12, stub);
    }
    {   // mov [rdi], ebp; mov [previous], ebp
        uint8_t* stub = c.p;
        uint8_t* previous = RipTarget(found[Chosen] + 2, 2, 6);
        c.b({0x9C, 0x50,0x51,0x52,0x53, 0x41,0x50, 0x41,0x51, 0x41,0x52, 0x41,0x53});
        c.b({0x48,0x89,0xE3, 0x48,0x83,0xE4,0xF0, 0x48,0x81,0xEC,0x80,0x00,0x00,0x00});
        for (int i = 0; i < 6; i++) c.b({0xF3,0x0F,0x7F,uint8_t(0x44 + i*8),0x24,uint8_t(0x20 + i*16)});
        c.b({0x48,0x89,0xF9, 0x89,0xEA});                        // rcx = rdi, edx = ebp
        c.b({0x49,0xB8}); c.imm(previous);                       // r8
        c.b({0x49,0xB9}); c.imm(data);                           // r9
        c.b({0x48,0xB8}); c.imm(reinterpret_cast<void*>(&StoreHeading)); c.b({0xFF,0xD0});
        for (int i = 0; i < 6; i++) c.b({0xF3,0x0F,0x6F,uint8_t(0x44 + i*8),0x24,uint8_t(0x20 + i*16)});
        c.b({0x48,0x89,0xDC, 0x41,0x5B, 0x41,0x5A, 0x41,0x59, 0x41,0x58, 0x5B,0x5A,0x59,0x58, 0x9D});
        c.jump(found[Chosen] + 8);
        hook(found[Chosen], 8, stub);
    }
    {   // r15d = 0 - heading  ->  r15d = heading with its float sign flipped
        uint8_t* stub = c.p;
        c.rip({0x44,0x8B,0x3D}, field);
        c.b({0x41,0x0F,0xBA,0xFF,0x1F});                         // btc r15d, 31
        c.jump(found[Negate] + 7);
        hook(found[Negate], 7, stub);
    }
    // int-to-float conversions become plain moves of the same length
    bytes(found[BlipA],   {0x66,0x41,0x0F,0x6E,0xC7});           // movd xmm0, r15d
    bytes(found[BlipB],   {0x66,0x41,0x0F,0x6E,0xF7});           // movd xmm6, r15d
    bytes(found[BlipC],   {0x66,0x41,0x0F,0x6E,0xC7});           // movd xmm0, r15d
    bytes(found[Pointer], {0x66,0x0F,0x6E,0xC7});                // movd xmm0, edi
    bytes(found[Area],    {0xF3,0x44,0x0F,0x10});                // movss xmm9, [heading]
    for (int i : {MapA, MapB}) {   // ecx = int(rotation)  ->  ecx = bits of float(rotation)
        uint8_t* stub = c.p;
        c.b({0x48,0x8D,0x64,0x24,0xF0, 0xF3,0x0F,0x7F,0x0C,0x24});   // lea rsp,[rsp-16]; save xmm1
        c.b({0xF2,0x0F,0x5A,0x8C,0x24,0x18,0x02,0x00,0x00});         // cvtsd2ss xmm1, [rsp+0x208+16]
        c.b({0x66,0x0F,0x7E,0xC9});                                  // movd ecx, xmm1
        c.b({0xF3,0x0F,0x6F,0x0C,0x24, 0x48,0x8D,0x64,0x24,0x10});   // restore
        c.jump(found[i] + 9);
        hook(found[i], 9, stub);
    }
    {   // cvtsi2sd xmm0, eax; or byte [rsp+0x100], 4
        uint8_t* stub = c.p;
        c.b({0x66,0x0F,0x6E,0xC0, 0x0F,0x5A,0xC0});                  // movd xmm0, eax; cvtps2pd xmm0, xmm0
        c.b({0x80,0x8C,0x24,0x00,0x01,0x00,0x00,0x04});
        c.jump(found[MapDouble] + 12);
        hook(found[MapDouble], 12, stub);
    }
    return true;
}
}
