asm("kexec:\nmov $11, %rax\nmov %rcx, %r10\nsyscall\nret");
void kexec(void* fn, int ver);

asm("blob_105:\n.incbin \"blob-ps4-105.bin\"\nblob_105_end:");
asm("blob_106:\n.incbin \"blob-ps4-106.bin\"\nblob_106_end:");
asm("blob_107:\n.incbin \"blob-ps4-107.bin\"\nblob_107_end:");
asm("blob_150:\n.incbin \"blob-ps4-150.bin\"\nblob_150_end:");
asm("blob_151:\n.incbin \"blob-ps4-151.bin\"\nblob_151_end:");
asm("blob_152:\n.incbin \"blob-ps4-152.bin\"\nblob_152_end:");
asm("blob_160:\n.incbin \"blob-ps4-160.bin\"\nblob_160_end:");
asm("blob_161:\n.incbin \"blob-ps4-161.bin\"\nblob_161_end:");
asm("blob_162:\n.incbin \"blob-ps4-162.bin\"\nblob_162_end:");
asm("blob_170:\n.incbin \"blob-ps4-170.bin\"\nblob_170_end:");
asm("blob_171:\n.incbin \"blob-ps4-171.bin\"\nblob_171_end:");
asm("blob_172:\n.incbin \"blob-ps4-172.bin\"\nblob_172_end:");
asm("blob_174:\n.incbin \"blob-ps4-174.bin\"\nblob_174_end:");
asm("blob_175:\n.incbin \"blob-ps4-175.bin\"\nblob_175_end:");
asm("blob_176:\n.incbin \"blob-ps4-176.bin\"\nblob_176_end:");
asm("blob_200:\n.incbin \"blob-ps4-200.bin\"\nblob_200_end:");
asm("blob_201:\n.incbin \"blob-ps4-201.bin\"\nblob_201_end:");
asm("blob_202:\n.incbin \"blob-ps4-202.bin\"\nblob_202_end:");
asm("blob_203:\n.incbin \"blob-ps4-203.bin\"\nblob_203_end:");
asm("blob_204:\n.incbin \"blob-ps4-204.bin\"\nblob_204_end:");
asm("blob_250:\n.incbin \"blob-ps4-250.bin\"\nblob_250_end:");
asm("blob_251:\n.incbin \"blob-ps4-251.bin\"\nblob_251_end:");
asm("blob_255:\n.incbin \"blob-ps4-255.bin\"\nblob_255_end:");
asm("blob_257:\n.incbin \"blob-ps4-257.bin\"\nblob_257_end:");
asm("blob_300:\n.incbin \"blob-ps4-300.bin\"\nblob_300_end:");
asm("blob_310:\n.incbin \"blob-ps4-310.bin\"\nblob_310_end:");
asm("blob_311:\n.incbin \"blob-ps4-311.bin\"\nblob_311_end:");
asm("blob_315:\n.incbin \"blob-ps4-315.bin\"\nblob_315_end:");
asm("blob_350:\n.incbin \"blob-ps4-350.bin\"\nblob_350_end:");
asm("blob_355:\n.incbin \"blob-ps4-355.bin\"\nblob_355_end:");
asm("blob_370:\n.incbin \"blob-ps4-370.bin\"\nblob_370_end:");
asm("blob_400:\n.incbin \"blob-ps4-400.bin\"\nblob_400_end:");
asm("blob_401:\n.incbin \"blob-ps4-401.bin\"\nblob_401_end:");
asm("blob_405:\n.incbin \"blob-ps4-405.bin\"\nblob_405_end:");
asm("blob_406:\n.incbin \"blob-ps4-406.bin\"\nblob_406_end:");
asm("blob_407:\n.incbin \"blob-ps4-407.bin\"\nblob_407_end:");
asm("blob_450:\n.incbin \"blob-ps4-450.bin\"\nblob_450_end:");
asm("blob_455:\n.incbin \"blob-ps4-455.bin\"\nblob_455_end:");
asm("blob_470:\n.incbin \"blob-ps4-470.bin\"\nblob_470_end:");
asm("blob_471:\n.incbin \"blob-ps4-471.bin\"\nblob_471_end:");
asm("blob_472:\n.incbin \"blob-ps4-472.bin\"\nblob_472_end:");
asm("blob_474:\n.incbin \"blob-ps4-474.bin\"\nblob_474_end:");
asm("blob_500:\n.incbin \"blob-ps4-500.bin\"\nblob_500_end:");
asm("blob_501:\n.incbin \"blob-ps4-501.bin\"\nblob_501_end:");
asm("blob_503:\n.incbin \"blob-ps4-503.bin\"\nblob_503_end:");
asm("blob_505:\n.incbin \"blob-ps4-505.bin\"\nblob_505_end:");
asm("blob_550:\n.incbin \"blob-ps4-550.bin\"\nblob_550_end:");
asm("blob_553:\n.incbin \"blob-ps4-553.bin\"\nblob_553_end:");
asm("blob_555:\n.incbin \"blob-ps4-555.bin\"\nblob_555_end:");
asm("blob_556:\n.incbin \"blob-ps4-556.bin\"\nblob_556_end:");
asm("blob_600:\n.incbin \"blob-ps4-600.bin\"\nblob_600_end:");
asm("blob_602:\n.incbin \"blob-ps4-602.bin\"\nblob_602_end:");
asm("blob_620:\n.incbin \"blob-ps4-620.bin\"\nblob_620_end:");
asm("blob_650:\n.incbin \"blob-ps4-650.bin\"\nblob_650_end:");
asm("blob_651:\n.incbin \"blob-ps4-651.bin\"\nblob_651_end:");
asm("blob_670:\n.incbin \"blob-ps4-670.bin\"\nblob_670_end:");
asm("blob_671:\n.incbin \"blob-ps4-671.bin\"\nblob_671_end:");
asm("blob_672:\n.incbin \"blob-ps4-672.bin\"\nblob_672_end:");
asm("blob_700:\n.incbin \"blob-ps4-700.bin\"\nblob_700_end:");
asm("blob_701:\n.incbin \"blob-ps4-701.bin\"\nblob_701_end:");
asm("blob_702:\n.incbin \"blob-ps4-702.bin\"\nblob_702_end:");
asm("blob_755:\n.incbin \"blob-ps4-755.bin\"\nblob_755_end:");
asm("blob_800:\n.incbin \"blob-ps4-800.bin\"\nblob_800_end:");
asm("blob_801:\n.incbin \"blob-ps4-801.bin\"\nblob_801_end:");
asm("blob_803:\n.incbin \"blob-ps4-803.bin\"\nblob_803_end:");
asm("blob_850:\n.incbin \"blob-ps4-850.bin\"\nblob_850_end:");
asm("blob_852:\n.incbin \"blob-ps4-852.bin\"\nblob_852_end:");
asm("blob_900:\n.incbin \"blob-ps4-900.bin\"\nblob_900_end:");
asm("blob_903:\n.incbin \"blob-ps4-903.bin\"\nblob_903_end:");
asm("blob_904:\n.incbin \"blob-ps4-904.bin\"\nblob_904_end:");
asm("blob_950:\n.incbin \"blob-ps4-950.bin\"\nblob_950_end:");
asm("blob_951:\n.incbin \"blob-ps4-951.bin\"\nblob_951_end:");
asm("blob_960:\n.incbin \"blob-ps4-960.bin\"\nblob_960_end:");
asm("blob_1000:\n.incbin \"blob-ps4-1000.bin\"\nblob_1000_end:");
asm("blob_1001:\n.incbin \"blob-ps4-1001.bin\"\nblob_1001_end:");
asm("blob_1050:\n.incbin \"blob-ps4-1050.bin\"\nblob_1050_end:");
asm("blob_1070:\n.incbin \"blob-ps4-1070.bin\"\nblob_1070_end:");
asm("blob_1071:\n.incbin \"blob-ps4-1071.bin\"\nblob_1071_end:");
asm("blob_1100:\n.incbin \"blob-ps4-1100.bin\"\nblob_1100_end:");
asm("blob_1102:\n.incbin \"blob-ps4-1102.bin\"\nblob_1102_end:");
asm("blob_1150:\n.incbin \"blob-ps4-1150.bin\"\nblob_1150_end:");
asm("blob_1152:\n.incbin \"blob-ps4-1152.bin\"\nblob_1152_end:");
asm("blob_1200:\n.incbin \"blob-ps4-1200.bin\"\nblob_1200_end:");
asm("blob_1202:\n.incbin \"blob-ps4-1202.bin\"\nblob_1202_end:");
asm("blob_1250:\n.incbin \"blob-ps4-1250.bin\"\nblob_1250_end:");
asm("blob_1252:\n.incbin \"blob-ps4-1252.bin\"\nblob_1252_end:");
asm("blob_1300:\n.incbin \"blob-ps4-1300.bin\"\nblob_1300_end:");
asm("blob_1302:\n.incbin \"blob-ps4-1302.bin\"\nblob_1302_end:");
asm("blob_1304:\n.incbin \"blob-ps4-1304.bin\"\nblob_1304_end:");
asm("blob_1350:\n.incbin \"blob-ps4-1350.bin\"\nblob_1350_end:");
asm("blob_1352:\n.incbin \"blob-ps4-1352.bin\"\nblob_1352_end:");
asm("blob_1400:\n.incbin \"blob-ps4-1400.bin\"\nblob_1400_end:");
asm("blob_1402:\n.incbin \"blob-ps4-1402.bin\"\nblob_1402_end:");
asm("blob_1404:\n.incbin \"blob-ps4-1404.bin\"\nblob_1404_end:");

extern char blob_105[];
extern char blob_105_end[];
extern char blob_106[];
extern char blob_106_end[];
extern char blob_107[];
extern char blob_107_end[];
extern char blob_150[];
extern char blob_150_end[];
extern char blob_151[];
extern char blob_151_end[];
extern char blob_152[];
extern char blob_152_end[];
extern char blob_160[];
extern char blob_160_end[];
extern char blob_161[];
extern char blob_161_end[];
extern char blob_162[];
extern char blob_162_end[];
extern char blob_170[];
extern char blob_170_end[];
extern char blob_171[];
extern char blob_171_end[];
extern char blob_172[];
extern char blob_172_end[];
extern char blob_174[];
extern char blob_174_end[];
extern char blob_175[];
extern char blob_175_end[];
extern char blob_176[];
extern char blob_176_end[];
extern char blob_200[];
extern char blob_200_end[];
extern char blob_201[];
extern char blob_201_end[];
extern char blob_202[];
extern char blob_202_end[];
extern char blob_203[];
extern char blob_203_end[];
extern char blob_204[];
extern char blob_204_end[];
extern char blob_250[];
extern char blob_250_end[];
extern char blob_251[];
extern char blob_251_end[];
extern char blob_255[];
extern char blob_255_end[];
extern char blob_257[];
extern char blob_257_end[];
extern char blob_300[];
extern char blob_300_end[];
extern char blob_310[];
extern char blob_310_end[];
extern char blob_311[];
extern char blob_311_end[];
extern char blob_315[];
extern char blob_315_end[];
extern char blob_350[];
extern char blob_350_end[];
extern char blob_355[];
extern char blob_355_end[];
extern char blob_370[];
extern char blob_370_end[];
extern char blob_400[];
extern char blob_400_end[];
extern char blob_401[];
extern char blob_401_end[];
extern char blob_405[];
extern char blob_405_end[];
extern char blob_406[];
extern char blob_406_end[];
extern char blob_407[];
extern char blob_407_end[];
extern char blob_450[];
extern char blob_450_end[];
extern char blob_455[];
extern char blob_455_end[];
extern char blob_470[];
extern char blob_470_end[];
extern char blob_471[];
extern char blob_471_end[];
extern char blob_472[];
extern char blob_472_end[];
extern char blob_474[];
extern char blob_474_end[];
extern char blob_500[];
extern char blob_500_end[];
extern char blob_501[];
extern char blob_501_end[];
extern char blob_503[];
extern char blob_503_end[];
extern char blob_505[];
extern char blob_505_end[];
extern char blob_550[];
extern char blob_550_end[];
extern char blob_553[];
extern char blob_553_end[];
extern char blob_555[];
extern char blob_555_end[];
extern char blob_556[];
extern char blob_556_end[];
extern char blob_600[];
extern char blob_600_end[];
extern char blob_602[];
extern char blob_602_end[];
extern char blob_620[];
extern char blob_620_end[];
extern char blob_650[];
extern char blob_650_end[];
extern char blob_651[];
extern char blob_651_end[];
extern char blob_670[];
extern char blob_670_end[];
extern char blob_671[];
extern char blob_671_end[];
extern char blob_672[];
extern char blob_672_end[];
extern char blob_700[];
extern char blob_700_end[];
extern char blob_701[];
extern char blob_701_end[];
extern char blob_702[];
extern char blob_702_end[];
extern char blob_755[];
extern char blob_755_end[];
extern char blob_800[];
extern char blob_800_end[];
extern char blob_801[];
extern char blob_801_end[];
extern char blob_803[];
extern char blob_803_end[];
extern char blob_850[];
extern char blob_850_end[];
extern char blob_852[];
extern char blob_852_end[];
extern char blob_900[];
extern char blob_900_end[];
extern char blob_903[];
extern char blob_903_end[];
extern char blob_904[];
extern char blob_904_end[];
extern char blob_950[];
extern char blob_950_end[];
extern char blob_951[];
extern char blob_951_end[];
extern char blob_960[];
extern char blob_960_end[];
extern char blob_1000[];
extern char blob_1000_end[];
extern char blob_1001[];
extern char blob_1001_end[];
extern char blob_1050[];
extern char blob_1050_end[];
extern char blob_1070[];
extern char blob_1070_end[];
extern char blob_1071[];
extern char blob_1071_end[];
extern char blob_1100[];
extern char blob_1100_end[];
extern char blob_1102[];
extern char blob_1102_end[];
extern char blob_1150[];
extern char blob_1150_end[];
extern char blob_1152[];
extern char blob_1152_end[];
extern char blob_1200[];
extern char blob_1200_end[];
extern char blob_1202[];
extern char blob_1202_end[];
extern char blob_1250[];
extern char blob_1250_end[];
extern char blob_1252[];
extern char blob_1252_end[];
extern char blob_1300[];
extern char blob_1300_end[];
extern char blob_1302[];
extern char blob_1302_end[];
extern char blob_1304[];
extern char blob_1304_end[];
extern char blob_1350[];
extern char blob_1350_end[];
extern char blob_1352[];
extern char blob_1352_end[];
extern char blob_1400[];
extern char blob_1400_end[];
extern char blob_1402[];
extern char blob_1402_end[];
extern char blob_1404[];
extern char blob_1404_end[];

/* get_syscall and load_start_module run in kernel mode (see load_tun_tsr). */
#define KEXEC_TEXT __attribute__((section("tun_kexec")))

KEXEC_TEXT static unsigned long long get_syscall()
{
    unsigned int eax, ecx = 0xc0000082, edx;
    asm volatile("rdmsr":"=a"(eax),"=d"(edx):"c"(ecx));
    return ((unsigned long long)edx)<<32|eax;
}

struct uap
{
    void* fn;
    int arg;
};

KEXEC_TEXT static void load_start_module(void* td, struct uap* uap)
{
    unsigned long long kernel_base = get_syscall() - 0x1c0;
    unsigned long long kernel_map;
    void*(*kmem_alloc)(unsigned long long, unsigned long long);
    int(*copyin)(const void*, void*, unsigned long long);
    char* blob;
    char* blob_end;
    if(uap->arg == 0x105)
    {
        // 1.05 offsets; Xfast_syscall is at +0x2ea100
        kernel_base = get_syscall() - 0x2ea100;
        kernel_map = *(unsigned long long*)(kernel_base + 0xf72c70);
        kmem_alloc = (void*)(kernel_base + 0x29d060);
        copyin = (void*)(kernel_base + 0x2fdfd0);
        blob = blob_105;
        blob_end = blob_105_end;
    }
    else if(uap->arg == 0x106)
    {
        // 1.06 offsets; Xfast_syscall is at +0x2ea100
        kernel_base = get_syscall() - 0x2ea100;
        kernel_map = *(unsigned long long*)(kernel_base + 0xf72c70);
        kmem_alloc = (void*)(kernel_base + 0x29d060);
        copyin = (void*)(kernel_base + 0x2fdfd0);
        blob = blob_106;
        blob_end = blob_106_end;
    }
    else if(uap->arg == 0x107)
    {
        // 1.07 offsets; Xfast_syscall is at +0x2ea100
        kernel_base = get_syscall() - 0x2ea100;
        kernel_map = *(unsigned long long*)(kernel_base + 0xf72c70);
        kmem_alloc = (void*)(kernel_base + 0x29d060);
        copyin = (void*)(kernel_base + 0x2fdfd0);
        blob = blob_107;
        blob_end = blob_107_end;
    }
    else if(uap->arg == 0x150)
    {
        // 1.50 offsets; Xfast_syscall is at +0x2ed8f0
        kernel_base = get_syscall() - 0x2ed8f0;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfa2c70);
        kmem_alloc = (void*)(kernel_base + 0x29f2f0);
        copyin = (void*)(kernel_base + 0x3019f0);
        blob = blob_150;
        blob_end = blob_150_end;
    }
    else if(uap->arg == 0x151)
    {
        // 1.51 offsets; Xfast_syscall is at +0x2edc70
        kernel_base = get_syscall() - 0x2edc70;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfa2c70);
        kmem_alloc = (void*)(kernel_base + 0x29f5f0);
        copyin = (void*)(kernel_base + 0x301d70);
        blob = blob_151;
        blob_end = blob_151_end;
    }
    else if(uap->arg == 0x152)
    {
        // 1.52 offsets; Xfast_syscall is at +0x2edd50
        kernel_base = get_syscall() - 0x2edd50;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfa2c70);
        kmem_alloc = (void*)(kernel_base + 0x29f6d0);
        copyin = (void*)(kernel_base + 0x301e50);
        blob = blob_152;
        blob_end = blob_152_end;
    }
    else if(uap->arg == 0x160)
    {
        // 1.60 offsets; Xfast_syscall is at +0x2efb10
        kernel_base = get_syscall() - 0x2efb10;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfa6c70);
        kmem_alloc = (void*)(kernel_base + 0x29fde0);
        copyin = (void*)(kernel_base + 0x303c10);
        blob = blob_160;
        blob_end = blob_160_end;
    }
    else if(uap->arg == 0x161)
    {
        // 1.61 offsets; Xfast_syscall is at +0x2efb10
        kernel_base = get_syscall() - 0x2efb10;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfa6c70);
        kmem_alloc = (void*)(kernel_base + 0x29fde0);
        copyin = (void*)(kernel_base + 0x303c10);
        blob = blob_161;
        blob_end = blob_161_end;
    }
    else if(uap->arg == 0x162)
    {
        // 1.62 offsets; Xfast_syscall is at +0x2efb10
        kernel_base = get_syscall() - 0x2efb10;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfa6c70);
        kmem_alloc = (void*)(kernel_base + 0x29fde0);
        copyin = (void*)(kernel_base + 0x303c10);
        blob = blob_162;
        blob_end = blob_162_end;
    }
    else if(uap->arg == 0x170)
    {
        // 1.70 offsets; Xfast_syscall is at +0x2fc740
        kernel_base = get_syscall() - 0x2fc740;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfe6d70);
        kmem_alloc = (void*)(kernel_base + 0x2a9700);
        copyin = (void*)(kernel_base + 0x3111a0);
        blob = blob_170;
        blob_end = blob_170_end;
    }
    else if(uap->arg == 0x171)
    {
        // 1.71 offsets; Xfast_syscall is at +0x2fc740
        kernel_base = get_syscall() - 0x2fc740;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfe6d70);
        kmem_alloc = (void*)(kernel_base + 0x2a9700);
        copyin = (void*)(kernel_base + 0x3111a0);
        blob = blob_171;
        blob_end = blob_171_end;
    }
    else if(uap->arg == 0x172)
    {
        // 1.72 offsets; Xfast_syscall is at +0x2fc740
        kernel_base = get_syscall() - 0x2fc740;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfe6d70);
        kmem_alloc = (void*)(kernel_base + 0x2a9700);
        copyin = (void*)(kernel_base + 0x3111a0);
        blob = blob_172;
        blob_end = blob_172_end;
    }
    else if(uap->arg == 0x174)
    {
        // 1.74 offsets; Xfast_syscall is at +0x2fc740
        kernel_base = get_syscall() - 0x2fc740;
        kernel_map = *(unsigned long long*)(kernel_base + 0xfe6d70);
        kmem_alloc = (void*)(kernel_base + 0x2a9700);
        copyin = (void*)(kernel_base + 0x3111a0);
        blob = blob_174;
        blob_end = blob_174_end;
    }
    else if(uap->arg == 0x175)
    {
        // 1.75 offsets; Xfast_syscall is at +0x2ff1f0
        kernel_base = get_syscall() - 0x2ff1f0;
        kernel_map = *(unsigned long long*)(kernel_base + 0xff6d70);
        kmem_alloc = (void*)(kernel_base + 0x2ab1f0);
        copyin = (void*)(kernel_base + 0x313c50);
        blob = blob_175;
        blob_end = blob_175_end;
    }
    else if(uap->arg == 0x176)
    {
        // 1.76 offsets; Xfast_syscall is at +0x2ff260
        kernel_base = get_syscall() - 0x2ff260;
        kernel_map = *(unsigned long long*)(kernel_base + 0xff6d70);
        kmem_alloc = (void*)(kernel_base + 0x2ab260);
        copyin = (void*)(kernel_base + 0x313cc0);
        blob = blob_176;
        blob_end = blob_176_end;
    }
    else if(uap->arg == 0x200)
    {
        // 2.00 offsets; Xfast_syscall is at +0x33dd70
        kernel_base = get_syscall() - 0x33dd70;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1064cf0);
        kmem_alloc = (void*)(kernel_base + 0x2e0580);
        copyin = (void*)(kernel_base + 0x353900);
        blob = blob_200;
        blob_end = blob_200_end;
    }
    else if(uap->arg == 0x201)
    {
        // 2.01 offsets; Xfast_syscall is at +0x33dde0
        kernel_base = get_syscall() - 0x33dde0;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1064cf0);
        kmem_alloc = (void*)(kernel_base + 0x2e05f0);
        copyin = (void*)(kernel_base + 0x353930);
        blob = blob_201;
        blob_end = blob_201_end;
    }
    else if(uap->arg == 0x202)
    {
        // 2.02 offsets; Xfast_syscall is at +0x33df20
        kernel_base = get_syscall() - 0x33df20;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1064cf0);
        kmem_alloc = (void*)(kernel_base + 0x2e0630);
        copyin = (void*)(kernel_base + 0x353b20);
        blob = blob_202;
        blob_end = blob_202_end;
    }
    else if(uap->arg == 0x203)
    {
        // 2.03 offsets; Xfast_syscall is at +0x33e100
        kernel_base = get_syscall() - 0x33e100;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1064cf0);
        kmem_alloc = (void*)(kernel_base + 0x2e0810);
        copyin = (void*)(kernel_base + 0x353d00);
        blob = blob_203;
        blob_end = blob_203_end;
    }
    else if(uap->arg == 0x204)
    {
        // 2.04 offsets; Xfast_syscall is at +0x33e100
        kernel_base = get_syscall() - 0x33e100;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1064cf0);
        kmem_alloc = (void*)(kernel_base + 0x2e0810);
        copyin = (void*)(kernel_base + 0x353d00);
        blob = blob_204;
        blob_end = blob_204_end;
    }
    else if(uap->arg == 0x250)
    {
        // 2.50 offsets; Xfast_syscall is at +0x344800
        kernel_base = get_syscall() - 0x344800;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1006970);
        kmem_alloc = (void*)(kernel_base + 0x2e3030);
        copyin = (void*)(kernel_base + 0x35ac40);
        blob = blob_250;
        blob_end = blob_250_end;
    }
    else if(uap->arg == 0x251)
    {
        // 2.51 offsets; Xfast_syscall is at +0x344820
        kernel_base = get_syscall() - 0x344820;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1006970);
        kmem_alloc = (void*)(kernel_base + 0x2e3030);
        copyin = (void*)(kernel_base + 0x35ac70);
        blob = blob_251;
        blob_end = blob_251_end;
    }
    else if(uap->arg == 0x255)
    {
        // 2.55 offsets; Xfast_syscall is at +0x345160
        kernel_base = get_syscall() - 0x345160;
        kernel_map = *(unsigned long long*)(kernel_base + 0x100a970);
        kmem_alloc = (void*)(kernel_base + 0x2e37d0);
        copyin = (void*)(kernel_base + 0x35b650);
        blob = blob_255;
        blob_end = blob_255_end;
    }
    else if(uap->arg == 0x257)
    {
        // 2.57 offsets; Xfast_syscall is at +0x345160
        kernel_base = get_syscall() - 0x345160;
        kernel_map = *(unsigned long long*)(kernel_base + 0x100a970);
        kmem_alloc = (void*)(kernel_base + 0x2e37d0);
        copyin = (void*)(kernel_base + 0x35b650);
        blob = blob_257;
        blob_end = blob_257_end;
    }
    else if(uap->arg == 0x300)
    {
        // 3.00 offsets; Xfast_syscall is at +0x369a30
        kernel_base = get_syscall() - 0x369a30;
        kernel_map = *(unsigned long long*)(kernel_base + 0x10dab78);
        kmem_alloc = (void*)(kernel_base + 0x3066e0);
        copyin = (void*)(kernel_base + 0x3809f0);
        blob = blob_300;
        blob_end = blob_300_end;
    }
    else if(uap->arg == 0x310)
    {
        // 3.10 offsets; Xfast_syscall is at +0x369b20
        kernel_base = get_syscall() - 0x369b20;
        kernel_map = *(unsigned long long*)(kernel_base + 0x10dab78);
        kmem_alloc = (void*)(kernel_base + 0x306780);
        copyin = (void*)(kernel_base + 0x380ae0);
        blob = blob_310;
        blob_end = blob_310_end;
    }
    else if(uap->arg == 0x311)
    {
        // 3.11 offsets; Xfast_syscall is at +0x369b20
        kernel_base = get_syscall() - 0x369b20;
        kernel_map = *(unsigned long long*)(kernel_base + 0x10dab78);
        kmem_alloc = (void*)(kernel_base + 0x306780);
        copyin = (void*)(kernel_base + 0x380ae0);
        blob = blob_311;
        blob_end = blob_311_end;
    }
    else if(uap->arg == 0x315)
    {
        // 3.15 offsets; Xfast_syscall is at +0x369c40
        kernel_base = get_syscall() - 0x369c40;
        kernel_map = *(unsigned long long*)(kernel_base + 0x10dab78);
        kmem_alloc = (void*)(kernel_base + 0x306730);
        copyin = (void*)(kernel_base + 0x380c30);
        blob = blob_315;
        blob_end = blob_315_end;
    }
    else if(uap->arg == 0x350)
    {
        // 3.50 offsets; Xfast_syscall is at +0x3a1ad0
        kernel_base = get_syscall() - 0x3a1ad0;
        kernel_map = *(unsigned long long*)(kernel_base + 0x196acc8);
        kmem_alloc = (void*)(kernel_base + 0x33b6f0);
        copyin = (void*)(kernel_base + 0x3b92a0);
        blob = blob_350;
        blob_end = blob_350_end;
    }
    else if(uap->arg == 0x355)
    {
        // 3.55 offsets; Xfast_syscall is at +0x3a1f10
        kernel_base = get_syscall() - 0x3a1f10;
        kernel_map = *(unsigned long long*)(kernel_base + 0x196acc8);
        kmem_alloc = (void*)(kernel_base + 0x33bb20);
        copyin = (void*)(kernel_base + 0x3b96e0);
        blob = blob_355;
        blob_end = blob_355_end;
    }
    else if(uap->arg == 0x370)
    {
        // 3.70 offsets; Xfast_syscall is at +0x3a2000
        kernel_base = get_syscall() - 0x3a2000;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1976cc8);
        kmem_alloc = (void*)(kernel_base + 0x33bbf0);
        copyin = (void*)(kernel_base + 0x3b97d0);
        blob = blob_370;
        blob_end = blob_370_end;
    }
    else if(uap->arg == 0x400)
    {
        // 4.00 offsets; Xfast_syscall is at +0x30ea00
        kernel_base = get_syscall() - 0x30ea00;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1fe71b8);
        kmem_alloc = (void*)(kernel_base + 0x3693d0);
        copyin = (void*)(kernel_base + 0x286cc0);
        blob = blob_400;
        blob_end = blob_400_end;
    }
    else if(uap->arg == 0x401)
    {
        // 4.01 offsets; Xfast_syscall is at +0x30ea00
        kernel_base = get_syscall() - 0x30ea00;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1fe71b8);
        kmem_alloc = (void*)(kernel_base + 0x3693d0);
        copyin = (void*)(kernel_base + 0x286cc0);
        blob = blob_401;
        blob_end = blob_401_end;
    }
    else if(uap->arg == 0x405)
    {
        // 4.05 offsets; Xfast_syscall is at +0x30eb30
        kernel_base = get_syscall() - 0x30eb30;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1fe71b8);
        kmem_alloc = (void*)(kernel_base + 0x369500);
        copyin = (void*)(kernel_base + 0x286df0);
        blob = blob_405;
        blob_end = blob_405_end;
    }
    else if(uap->arg == 0x406)
    {
        // 4.06 offsets; Xfast_syscall is at +0x30eb40
        kernel_base = get_syscall() - 0x30eb40;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1fe71b8);
        kmem_alloc = (void*)(kernel_base + 0x369510);
        copyin = (void*)(kernel_base + 0x286df0);
        blob = blob_406;
        blob_end = blob_406_end;
    }
    else if(uap->arg == 0x407)
    {
        // 4.07 offsets; Xfast_syscall is at +0x30eb40
        kernel_base = get_syscall() - 0x30eb40;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1feb1b8);
        kmem_alloc = (void*)(kernel_base + 0x369510);
        copyin = (void*)(kernel_base + 0x286df0);
        blob = blob_407;
        blob_end = blob_407_end;
    }
    else if(uap->arg == 0x450)
    {
        // 4.50 offsets; Xfast_syscall is at +0x3095d0
        kernel_base = get_syscall() - 0x3095d0;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1b31218);
        kmem_alloc = (void*)(kernel_base + 0x16ecd0);
        copyin = (void*)(kernel_base + 0x14a890);
        blob = blob_450;
        blob_end = blob_450_end;
    }
    else if(uap->arg == 0x455)
    {
        // 4.55 offsets; Xfast_syscall is at +0x3095d0
        kernel_base = get_syscall() - 0x3095d0;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1b31218);
        kmem_alloc = (void*)(kernel_base + 0x16ecd0);
        copyin = (void*)(kernel_base + 0x14a890);
        blob = blob_455;
        blob_end = blob_455_end;
    }
    else if(uap->arg == 0x470)
    {
        // 4.70 offsets; Xfast_syscall is at +0x30b840
        kernel_base = get_syscall() - 0x30b840;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1b39218);
        kmem_alloc = (void*)(kernel_base + 0x16df30);
        copyin = (void*)(kernel_base + 0x149f20);
        blob = blob_470;
        blob_end = blob_470_end;
    }
    else if(uap->arg == 0x471)
    {
        // 4.71 offsets; Xfast_syscall is at +0x30b7d0
        kernel_base = get_syscall() - 0x30b7d0;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1b39218);
        kmem_alloc = (void*)(kernel_base + 0x16df30);
        copyin = (void*)(kernel_base + 0x149f20);
        blob = blob_471;
        blob_end = blob_471_end;
    }
    else if(uap->arg == 0x472)
    {
        // 4.72 offsets; Xfast_syscall is at +0x30b7d0
        kernel_base = get_syscall() - 0x30b7d0;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1b39218);
        kmem_alloc = (void*)(kernel_base + 0x16df30);
        copyin = (void*)(kernel_base + 0x149f20);
        blob = blob_472;
        blob_end = blob_472_end;
    }
    else if(uap->arg == 0x474)
    {
        // 4.74 offsets; Xfast_syscall is at +0x30b7d0
        kernel_base = get_syscall() - 0x30b7d0;
        kernel_map = *(unsigned long long*)(kernel_base + 0x1b39218);
        kmem_alloc = (void*)(kernel_base + 0x16df30);
        copyin = (void*)(kernel_base + 0x149f20);
        blob = blob_474;
        blob_end = blob_474_end;
    }
    else if(uap->arg == 0x500)
    {
        // 5.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x1ac60e0);
        kmem_alloc = (void*)(kernel_base + 0xfcb70);
        copyin = (void*)(kernel_base + 0x1ea600);
        blob = blob_500;
        blob_end = blob_500_end;
    }
    else if(uap->arg == 0x501)
    {
        // 5.01 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x1ac60e0);
        kmem_alloc = (void*)(kernel_base + 0xfcb70);
        copyin = (void*)(kernel_base + 0x1ea600);
        blob = blob_501;
        blob_end = blob_501_end;
    }
    else if(uap->arg == 0x503)
    {
        // 5.03 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x1ac60e0);
        kmem_alloc = (void*)(kernel_base + 0xfcc80);
        copyin = (void*)(kernel_base + 0x1ea710);
        blob = blob_503;
        blob_end = blob_503_end;
    }
    else if(uap->arg == 0x505)
    {
        // 5.05 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x1ac60e0);
        kmem_alloc = (void*)(kernel_base + 0xfcc80);
        copyin = (void*)(kernel_base + 0x1ea710);
        blob = blob_505;
        blob_end = blob_505_end;
    }
    else if(uap->arg == 0x550)
    {
        // 5.50 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x217bbb0);
        kmem_alloc = (void*)(kernel_base + 0x141fa0);
        copyin = (void*)(kernel_base + 0x405bb0);
        blob = blob_550;
        blob_end = blob_550_end;
    }
    else if(uap->arg == 0x553)
    {
        // 5.53 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x217bbb0);
        kmem_alloc = (void*)(kernel_base + 0x141f70);
        copyin = (void*)(kernel_base + 0x405ab0);
        blob = blob_553;
        blob_end = blob_553_end;
    }
    else if(uap->arg == 0x555)
    {
        // 5.55 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x217fbb0);
        kmem_alloc = (void*)(kernel_base + 0x1422e0);
        copyin = (void*)(kernel_base + 0x405e70);
        blob = blob_555;
        blob_end = blob_555_end;
    }
    else if(uap->arg == 0x556)
    {
        // 5.56 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21c7d88);
        kmem_alloc = (void*)(kernel_base + 0x270400);
        copyin = (void*)(kernel_base + 0x1148f0);
        blob = blob_556;
        blob_end = blob_556_end;
    }
    else if(uap->arg == 0x600)
    {
        // 6.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21c7d88);
        kmem_alloc = (void*)(kernel_base + 0x270400);
        copyin = (void*)(kernel_base + 0x1148f0);
        blob = blob_600;
        blob_end = blob_600_end;
    }
    else if(uap->arg == 0x602)
    {
        // 6.02 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21c7d88);
        kmem_alloc = (void*)(kernel_base + 0x270400);
        copyin = (void*)(kernel_base + 0x1148f0);
        blob = blob_602;
        blob_end = blob_602_end;
    }
    else if(uap->arg == 0x620)
    {
        // 6.20 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21cbd88);
        kmem_alloc = (void*)(kernel_base + 0x270420);
        copyin = (void*)(kernel_base + 0x1148f0);
        blob = blob_620;
        blob_end = blob_620_end;
    }
    else if(uap->arg == 0x650)
    {
        // 6.50 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x220dfc0);
        kmem_alloc = (void*)(kernel_base + 0x250380);
        copyin = (void*)(kernel_base + 0x3c13f0);
        blob = blob_650;
        blob_end = blob_650_end;
    }
    else if(uap->arg == 0x651)
    {
        // 6.51 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x220dfc0);
        kmem_alloc = (void*)(kernel_base + 0x250380);
        copyin = (void*)(kernel_base + 0x3c13f0);
        blob = blob_651;
        blob_end = blob_651_end;
    }
    else if(uap->arg == 0x670)
    {
        // 6.70 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x220dfc0);
        kmem_alloc = (void*)(kernel_base + 0x250730);
        copyin = (void*)(kernel_base + 0x3c17a0);
        blob = blob_670;
        blob_end = blob_670_end;
    }
    else if(uap->arg == 0x671)
    {
        // 6.71 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x220dfc0);
        kmem_alloc = (void*)(kernel_base + 0x250730);
        copyin = (void*)(kernel_base + 0x3c17a0);
        blob = blob_671;
        blob_end = blob_671_end;
    }
    else if(uap->arg == 0x672)
    {
        // 6.72 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x220dfc0);
        kmem_alloc = (void*)(kernel_base + 0x250730);
        copyin = (void*)(kernel_base + 0x3c17a0);
        blob = blob_672;
        blob_end = blob_672_end;
    }
    else if(uap->arg == 0x700)
    {
        // 7.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21c8ee0);
        kmem_alloc = (void*)(kernel_base + 0x1170f0);
        copyin = (void*)(kernel_base + 0x2f230);
        blob = blob_700;
        blob_end = blob_700_end;
    }
    else if(uap->arg == 0x701)
    {
        // 7.01 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21c8ee0);
        kmem_alloc = (void*)(kernel_base + 0x1170f0);
        copyin = (void*)(kernel_base + 0x2f230);
        blob = blob_701;
        blob_end = blob_701_end;
    }
    else if(uap->arg == 0x702)
    {
        // 7.02 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21c8ee0);
        kmem_alloc = (void*)(kernel_base + 0x1170f0);
        copyin = (void*)(kernel_base + 0x2f230);
        blob = blob_702;
        blob_end = blob_702_end;
    }
    else if(uap->arg >= 0x750 && uap->arg <= 0x755)
    {
        // 7.5x offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21405b8);
        kmem_alloc = (void*)(kernel_base + 0x1753e0);
        copyin = (void*)(kernel_base + 0x28f9f0);
        blob = blob_755;
        blob_end = blob_755_end;
    }
    else if(uap->arg == 0x800)
    {
        // 8.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x1b243e0);
        kmem_alloc = (void*)(kernel_base + 0x1b3f0);
        copyin = (void*)(kernel_base + 0x25e3b0);
        blob = blob_800;
        blob_end = blob_800_end;
    }
    else if(uap->arg == 0x801)
    {
        // 8.01 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x1b243e0);
        kmem_alloc = (void*)(kernel_base + 0x1b3f0);
        copyin = (void*)(kernel_base + 0x25e3b0);
        blob = blob_801;
        blob_end = blob_801_end;
    }
    else if(uap->arg == 0x803)
    {
        // 8.03 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x1b243e0);
        kmem_alloc = (void*)(kernel_base + 0x1b3f0);
        copyin = (void*)(kernel_base + 0x25e3b0);
        blob = blob_803;
        blob_end = blob_803_end;
    }
    else if(uap->arg == 0x850)
    {
        // 8.50 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x1c64228);
        kmem_alloc = (void*)(kernel_base + 0x2199a0);
        copyin = (void*)(kernel_base + 0x3a42e0);
        blob = blob_850;
        blob_end = blob_850_end;
    }
    else if(uap->arg == 0x852)
    {
        // 8.52 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x1c64228);
        kmem_alloc = (void*)(kernel_base + 0x2199a0);
        copyin = (void*)(kernel_base + 0x3a42e0);
        blob = blob_852;
        blob_end = blob_852_end;
    }
    else if(uap->arg == 0x900)
    {
        // 9.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x2268d48);
        kmem_alloc = (void*)(kernel_base + 0x37be70);
        copyin = (void*)(kernel_base + 0x2716a0);
        blob = blob_900;
        blob_end = blob_900_end;
    }
    else if(uap->arg == 0x903)
    {
        // 9.03 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x2264d48);
        kmem_alloc = (void*)(kernel_base + 0x37a070);
        copyin = (void*)(kernel_base + 0x271320);
        blob = blob_903;
        blob_end = blob_903_end;
    }
    else if(uap->arg == 0x904)
    {
        // 9.04 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x2264d48);
        kmem_alloc = (void*)(kernel_base + 0x37a070);
        copyin = (void*)(kernel_base + 0x271320);
        blob = blob_904;
        blob_end = blob_904_end;
    }
    else if(uap->arg == 0x950)
    {
        // 9.50 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x2147830);
        kmem_alloc = (void*)(kernel_base + 0x1889d0);
        copyin = (void*)(kernel_base + 0x201eb0);
        blob = blob_950;
        blob_end = blob_950_end;
    }
    else if(uap->arg == 0x951)
    {
        // 9.51 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x2147830);
        kmem_alloc = (void*)(kernel_base + 0x1889d0);
        copyin = (void*)(kernel_base + 0x201eb0);
        blob = blob_951;
        blob_end = blob_951_end;
    }
    else if(uap->arg == 0x960)
    {
        // 9.60 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x2147830);
        kmem_alloc = (void*)(kernel_base + 0x1889d0);
        copyin = (void*)(kernel_base + 0x201eb0);
        blob = blob_960;
        blob_end = blob_960_end;
    }
    else if(uap->arg == 0x1000)
    {
        // 10.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x227bef8);
        kmem_alloc = (void*)(kernel_base + 0x33b040);
        copyin = (void*)(kernel_base + 0x472f10);
        blob = blob_1000;
        blob_end = blob_1000_end;
    }
    else if(uap->arg == 0x1001)
    {
        // 10.01 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x227bef8);
        kmem_alloc = (void*)(kernel_base + 0x33b040);
        copyin = (void*)(kernel_base + 0x472f10);
        blob = blob_1001;
        blob_end = blob_1001_end;
    }
    else if(uap->arg == 0x1050)
    {
        // 10.50 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22a9250);
        kmem_alloc = (void*)(kernel_base + 0x428960);
        copyin = (void*)(kernel_base + 0xd7560);
        blob = blob_1050;
        blob_end = blob_1050_end;
    }
    else if(uap->arg == 0x1070)
    {
        // 10.70 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22a9250);
        kmem_alloc = (void*)(kernel_base + 0x428960);
        copyin = (void*)(kernel_base + 0xd7560);
        blob = blob_1070;
        blob_end = blob_1070_end;
    }
    else if(uap->arg == 0x1071)
    {
        // 10.71 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22a9250);
        kmem_alloc = (void*)(kernel_base + 0x428960);
        copyin = (void*)(kernel_base + 0xd7560);
        blob = blob_1071;
        blob_end = blob_1071_end;
    }
    else if(uap->arg == 0x1100)
    {
        // 11.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21ff130);
        kmem_alloc = (void*)(kernel_base + 0x245e10);
        copyin = (void*)(kernel_base + 0x2ddfe0);
        blob = blob_1100;
        blob_end = blob_1100_end;
    }
    else if(uap->arg == 0x1102)
    {
        // 11.02 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x21ff130);
        kmem_alloc = (void*)(kernel_base + 0x245e30);
        copyin = (void*)(kernel_base + 0x2de000);
        blob = blob_1102;
        blob_end = blob_1102_end;
    }
    else if(uap->arg == 0x1150)
    {
        // 11.50 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x4657a0);
        copyin = (void*)(kernel_base + 0x2bd590);
        blob = blob_1150;
        blob_end = blob_1150_end;
    }
    else if(uap->arg == 0x1152)
    {
        // 11.52 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x4657a0);
        copyin = (void*)(kernel_base + 0x2bd590);
        blob = blob_1152;
        blob_end = blob_1152_end;
    }
    else if(uap->arg == 0x1200)
    {
        // 12.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x4659e0);
        copyin = (void*)(kernel_base + 0x2bd670);
        blob = blob_1200;
        blob_end = blob_1200_end;
    }
    else if(uap->arg == 0x1202)
    {
        // 12.02 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x4659e0);
        copyin = (void*)(kernel_base + 0x2bd670);
        blob = blob_1202;
        blob_end = blob_1202_end;
    }
    else if(uap->arg == 0x1250)
    {
        // 12.50 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x465a20);
        copyin = (void*)(kernel_base + 0x2bd6b0);
        blob = blob_1250;
        blob_end = blob_1250_end;
    }
    else if(uap->arg == 0x1252)
    {
        // 12.52 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x465a20);
        copyin = (void*)(kernel_base + 0x2bd6b0);
        blob = blob_1252;
        blob_end = blob_1252_end;
    }
    else if(uap->arg == 0x1300)
    {
        // 13.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x465a40);
        copyin = (void*)(kernel_base + 0x2bd6d0);
        blob = blob_1300;
        blob_end = blob_1300_end;
    }
    else if(uap->arg == 0x1302)
    {
        // 13.02 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x465a50);
        copyin = (void*)(kernel_base + 0x2bd6e0);
        blob = blob_1302;
        blob_end = blob_1302_end;
    }
    else if(uap->arg == 0x1304)
    {
        // 13.04 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x465a50);
        copyin = (void*)(kernel_base + 0x2bd6e0);
        blob = blob_1304;
        blob_end = blob_1304_end;
    }
    else if(uap->arg == 0x1350)
    {
        // 13.50 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x465e90);
        copyin = (void*)(kernel_base + 0x2bd6f0);
        blob = blob_1350;
        blob_end = blob_1350_end;
    }
    else if(uap->arg == 0x1352)
    {
        // 13.52 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x466290);
        copyin = (void*)(kernel_base + 0x2bd790);
        blob = blob_1352;
        blob_end = blob_1352_end;
    }
    else if(uap->arg == 0x1400)
    {
        // 14.00 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x466540);
        copyin = (void*)(kernel_base + 0x2bda40);
        blob = blob_1400;
        blob_end = blob_1400_end;
    }
    else if(uap->arg == 0x1402)
    {
        // 14.02 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x466920);
        copyin = (void*)(kernel_base + 0x2bdd40);
        blob = blob_1402;
        blob_end = blob_1402_end;
    }
    else if(uap->arg == 0x1404)
    {
        // 14.04 offsets
        kernel_map = *(unsigned long long*)(kernel_base + 0x22d1d50);
        kmem_alloc = (void*)(kernel_base + 0x466890);
        copyin = (void*)(kernel_base + 0x2bdcb0);
        blob = blob_1404;
        blob_end = blob_1404_end;
    }
    else
        return;
    char* buf = kmem_alloc(kernel_map, blob_end - blob);
    copyin(blob, buf, blob_end - blob);
    ((void(*)(void*))buf)(td);
}

/* kexec runs load_start_module in kernel mode, where the kernel's page
   fault handler panics on any fault at a user address made without a
   recovery handler (Fatal trap 12). That code is this eboot's text, which
   is mapped on demand: its pages, the tun_kexec section placed by
   app/link.x, are wired with mlock for the duration of the call. If they
   cannot be, the payload is not loaded. */
extern const char __kexec_text_start[], __kexec_text_end[];
int mlock(const void* addr, unsigned long len);
int munlock(const void* addr, unsigned long len);
int* __error(void);
void trace_log(const char* fmt, ...);

void load_tun_tsr(int ver)
{
    unsigned long len = __kexec_text_end - __kexec_text_start;
    if(mlock(__kexec_text_start, len))
    {
        trace_log("tun: kexec code not wired (mlock errno %d), payload not loaded", *__error());
        return;
    }
    kexec(load_start_module, ver);
    munlock(__kexec_text_start, len);
}

#include "tun_build.h"

/* The build of the payloads above, the one the driver answers on
   /dev/tunctl once loaded (TUN_IOC_GET_BUILD). */
unsigned int tun_payload_build(void)
{
    return TUN_BUILD;
}
