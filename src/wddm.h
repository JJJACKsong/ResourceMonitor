/* x64 subset of the Windows SDK d3dkmthk.h ABI for MinGW. */
typedef struct { UINT handle; LUID luid; ULONG sources; BOOL precise; } MeterAdapter;
typedef struct { ULONG count; MeterAdapter list[16]; } MeterAdapters;
typedef struct { UINT index; UINT64 clocks[5]; ULONG rpm, power, deciC; BYTE state; } MeterPerf;
typedef struct { UINT handle, type; void *data; UINT size; } MeterInfo;
typedef struct {
    UINT type; LUID luid; HANDLE process;
    union { UINT64 runtime; struct { UINT segments, nodes; } adapter; BYTE reserved[0x308]; } result;
    UINT node;
} MeterStats;
_Static_assert(sizeof(MeterStats)==0x328 && offsetof(MeterStats,node)==0x320 && sizeof(MeterPerf)==64,"WDDM x64 ABI");
typedef LONG (WINAPI *MeterCall)(void *);

/* The sampler owns these counters. Derive load from the busiest engine on
   the same adapter that reports temperature, without walking every PID. */
static BOOL meter_gpu(double *temp, double *load)
{
    static LUID last;
    static UINT64 previous[64], stamp;
    static UINT oldCount;
    static MeterCall enumerate, query, stats, release;
    if (!enumerate) {
        HMODULE m = LoadLibraryExW(L"gdi32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        enumerate = LOADFN(m, MeterCall, "D3DKMTEnumAdapters");
        query = LOADFN(m, MeterCall, "D3DKMTQueryAdapterInfo");
        stats = LOADFN(m, MeterCall, "D3DKMTQueryStatistics");
        release = LOADFN(m, MeterCall, "D3DKMTCloseAdapter");
    }
    MeterAdapters a = {0};
    *temp = *load = NAN;
    if (!enumerate || !query || !release || !stats || enumerate(&a)) return FALSE;
    BOOL ok = FALSE;
    for (UINT i=0; i<a.count && i<16; ++i) {
        MeterAdapter *ad = &a.list[i];
        MeterPerf p = {0};
        MeterInfo q = {ad->handle, 62, &p, sizeof p};
        if (!ok && !query(&q) && p.deciC && p.deciC <= 1300) {
            *temp = p.deciC / 10.0;
            MeterStats s = {0};
            s.luid = ad->luid;
            UINT n = stats(&s) ? 0 : s.result.adapter.nodes;
            UINT64 now = GetTickCount64(), values[64];
            ok = n && n <= ARRAYSIZE(values);
            for (UINT j=0; ok && j<n; j++) {
                s.type = 5;
                s.node = j;
                ok = stats(&s)==0;
                values[j] = s.result.runtime;
            }
            if (ok) {
                if (stamp && now>stamp && oldCount==n && !memcmp(&last,&ad->luid,sizeof last)) {
                    UINT64 peak = 0;
                    for (UINT j=0; j<n; ++j)
                        if (values[j]>=previous[j] && values[j]-previous[j]>peak)
                            peak = values[j]-previous[j];
                    /* GPU running time is returned in 100 ns ticks. */
                    *load = fmin(100., (double)peak / (100. * (now-stamp)));
                }
                memcpy(previous, values, n*sizeof *values);
                stamp = now; oldCount = n; last = ad->luid;
            }
        }
        release(&ad->handle);
    }
    if (!ok) stamp = 0;
    return ok;
}
