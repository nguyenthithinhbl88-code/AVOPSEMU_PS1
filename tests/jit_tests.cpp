#include "core.hpp"
#include "jit.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
// Edge operands for DIV/DIVU, then enough large blocks to wrap the 1 MiB code cache several times.
static bool divide_and_cache_tests(){
    const uint32_t v[]={0,1,2,7,0xffffffffu,0xfffffff9u,0x7fffffffu,0x80000000u,0x80000001u};
    auto jb=std::make_unique<ps1::Bus>(),ib=std::make_unique<ps1::Bus>();
    ps1::Cpu j(*jb),i(*ib);j.jit_enabled=true;
    auto both=[&](const uint32_t* code,unsigned words,uint32_t a,uint32_t b){
        for(ps1::Cpu* c:{&i,&j}){
            std::memcpy(c->bus.ram.data()+0x1000,code,words*4);
            c->r[1]=a;c->r[2]=b;c->pc=0x80001000;c->next_pc=0x80001004;c->run(40*words);
        }
        return i.r==j.r&&i.hi==j.hi&&i.lo==j.lo&&i.pc==j.pc;
    };
    for(uint32_t f=26;f<=27;f++)for(uint32_t a:v)for(uint32_t b:v){
        const uint32_t code[]={0x00220000u|f,0x00001812,0x00002010,0,0x08000400,0}; // div(u) r1,r2; mflo; mfhi; j
        if(!both(code,6,a,b))return false;
    }
    for(unsigned n=0;n<1200;n++){
        uint32_t code[34];
        for(unsigned k=0;k<32;k++)code[k]=0x0022001au|((n+k)&1);
        code[n%31]=0x24630000u|n; // addiu r3,r3,n: makes each block different
        code[32]=0x08000400;code[33]=0;
        if(!both(code,34,v[n%9],v[(n/9)%9]))return false;
    }
    std::printf("div/cache: compiled=%llu\n",(unsigned long long)j.jit->compiled);
    return j.jit->compiled>600;
}
// ---- LW/SW and load delay ----
static uint32_t itype(unsigned op,unsigned s,unsigned t,uint32_t imm){return (op<<26)|(s<<21)|(t<<16)|(imm&0xffff);}
static uint32_t lw(unsigned t,unsigned s,uint32_t o){return itype(35,s,t,o);}
static uint32_t sw(unsigned t,unsigned s,uint32_t o){return itype(43,s,t,o);}
static uint32_t addu(unsigned d,unsigned s,unsigned t){return (s<<21)|(t<<16)|(d<<11)|33;}

// Hand-written expectations, so a mistake shared by interpreter and JIT would still show.
static bool load_delay_directed_tests(){
    const uint32_t code[]={
        lw(1,20,0),addu(2,1,0),addu(3,1,0),          // delay slot sees the old r1
        lw(4,20,0),itype(13,0,4,5),addu(5,4,0),      // the delay slot's own write wins
        lw(6,20,0),lw(6,20,4),addu(7,6,0),0,         // second load of r6 cancels the first
        lw(8,20,0),sw(8,20,8),                       // SW stores the old r8
        lw(21,20,12),lw(9,21,0),                     // address uses the old base register
        lw(0,20,0),addu(10,0,0),                     // load to r0
        0x08000400,0};                               // j 0x80001000
    auto bus=std::make_unique<ps1::Bus>();ps1::Cpu c(*bus);c.jit_enabled=true;
    std::memcpy(bus->ram.data()+0x1000,code,sizeof(code));
    const uint32_t data[]={111,222,0,0x80020000};
    for(int round=0;round<200;round++){
        std::memcpy(bus->ram.data()+0x10000,data,sizeof(data));
        bus->write32(0x80010020,333);bus->write32(0x80020000,444);
        c.r={};c.r[1]=1;c.r[6]=6;c.r[8]=8;c.r[20]=0x80010000;c.r[21]=0x80010020;
        c.pc=0x80001000;c.next_pc=0x80001004;c.pending_reg=0;
        c.run(sizeof(code)/4);
        if(c.r[2]!=1||c.r[3]!=111||c.r[4]!=5||c.r[5]!=5||c.r[7]!=6||c.r[6]!=222||bus->read32(0x80010008)!=8
           ||c.r[9]!=333||c.r[21]!=0x80020000||c.r[10]!=0||c.r[0]!=0){std::printf("directed round %d\n",round);return false;}
    }
    return c.jit&&c.jit->executed>1000;
}

// A hot block whose SW rewrites one of its own later instructions: the new word must execute.
static bool self_modify_directed_test(){
    const uint32_t code[]={itype(9,3,3,1),sw(26,23,12),0,itype(9,0,2,1),0x08000400,0};
    auto bus=std::make_unique<ps1::Bus>();ps1::Cpu c(*bus);c.jit_enabled=true;
    for(int round=0;round<200;round++){
        std::memcpy(bus->ram.data()+0x1000,code,sizeof(code));
        c.r[2]=0;c.r[23]=0x80001000;c.r[26]=itype(9,0,2,77);
        c.pc=0x80001000;c.next_pc=0x80001004;c.run(6);
        if(c.r[2]!=77){std::printf("self-modify round %d r2=%u\n",round,c.r[2]);return false;}
    }
    return c.jit&&c.jit->executed>0;
}

// Timer interrupts landing inside load-heavy blocks: every IRQ must be taken at the same instruction as with step().
// RAM loads cost extra ticks, so this checks that a block never runs past the quiet window.
static bool irq_timing_test(){
    const uint32_t handler[]={0x401a7000,(28u<<16)|(29u<<11)|(5u<<6),addu(28,29,28),addu(28,28,26),sw(0,30,0x1070),0x03400008,0x42000010};
    for(unsigned shape=0;shape<2;shape++)for(unsigned target=37;target<700;target+=11){ // shape 1: LW wait loop (idle skip)
        std::unique_ptr<ps1::Bus> bus[2];std::unique_ptr<ps1::Cpu> cpu[2];
        for(int k=0;k<2;k++){
            bus[k]=std::make_unique<ps1::Bus>();cpu[k]=std::make_unique<ps1::Cpu>(*bus[k]);
            uint32_t code[34];
            for(unsigned i=0;i<32;i++)code[i]=lw(1+i%8,20,i*4);
            code[32]=0x08000400;code[33]=0;
            if(shape){const uint32_t wait[]={lw(1,20,0),0,addu(2,1,0),itype(4,0,0,0xfffc),0};std::memcpy(code,wait,sizeof(wait));}
            std::memcpy(bus[k]->ram.data()+0x1000,code,sizeof(code));
            std::memcpy(bus[k]->ram.data()+0x80,handler,sizeof(handler));
            bus[k]->write32(0x1f801128,target);bus[k]->write32(0x1f801124,0x58);bus[k]->write32(0x1f801074,0x40);
            auto& c=*cpu[k];c.r[20]=0x80010000;c.r[30]=0x1f800000;c.cop0[12]=0x401;
            c.pc=0x80001000;c.next_pc=0x80001004;c.jit_enabled=k==1;c.fast_run_enabled=k==1;
            c.run(60000);
        }
        auto& a=*cpu[0];auto& b=*cpu[1];
        if(!a.interrupts||a.interrupts!=b.interrupts||a.r!=b.r||a.pc!=b.pc||std::memcmp(a.trace.data(),b.trace.data(),sizeof(a.trace))){
            std::printf("irq target %u: %llu/%llu\n",target,(unsigned long long)a.interrupts,(unsigned long long)b.interrupts);return false;}
    }
    return true;
}

// Random programs full of LW/SW: RAM and its mirrors, scratchpad, timer MMIO, misaligned (exception), stores into the
// running code, the watched byte, isolated cache, odd run() sizes and a load pending on entry. Compared with step().
static bool load_store_random_tests(){
    std::mt19937 g(7);
    uint64_t native=0;
    const unsigned funcs[]={0,2,3,33,35,36,37,38,42,43,16,18,24,27};
    const uint32_t bases[]={0x80010000u,0x1f800000u,0x00210000u,0x80001000u,0x801f0060u,0x1f801100u};
    for(int run=0;run<1500;run++){
        uint32_t code[80];
        auto reg=[&]{return 1+g()%8;};
        for(int i=0;i<72;i++){
            const unsigned pick=g()%100;
            if(pick<45){
                const bool store=g()%3==0;
                unsigned base=20+(g()%10<7?g()%2:g()%3);
                uint32_t off=(g()%64)*4;
                if(g()%40==0){base=24;off=g()%32;off&=~3u;}      // around the watched byte
                if(g()%60==0)base=25,off=(g()%3)*16;             // timers (MMIO)
                if(g()%200==0)off|=1+g()%3;                      // address error
                unsigned t=g()%10==0?0:reg();
                if(store&&g()%25==0){base=23;t=26+g()%2;off=(g()%72)*4;} // self-modifying
                code[i]=store?sw(t,base,off):lw(t,base,off);
            }else if(pick<52&&i<68)code[i]=itype(4+g()%2,reg(),reg(),1+g()%3);
            else if(pick<75)code[i]=itype(9+g()%7,reg(),reg(),g());
            else code[i]=(reg()<<21)|(reg()<<16)|(reg()<<11)|((g()%32)<<6)|funcs[g()%14];
        }
        for(int i=72;i<78;i++)code[i]=0;
        code[78]=0x08000400;code[79]=0;
        uint32_t handler[16];unsigned h=0; // restore bases, restart
        for(unsigned i=0;i<6;i++){handler[h++]=itype(15,0,20+i,bases[i]>>16);handler[h++]=itype(13,20+i,20+i,bases[i]);}
        handler[h++]=0x08000400;handler[h++]=0;
        uint32_t init[32]={};
        for(int i=1;i<20;i++)init[i]=g();
        for(unsigned i=0;i<6;i++)init[20+i]=bases[i];
        init[26]=0x24210001;init[27]=0x8e820004; // addiu r1,r1,1 / lw r2,4(r20)
        const uint32_t seed=g(),pend=g()%2?1+g()%8:0,pend_value=g();
        const uint32_t sr=run%13==0?0x10000u:0;
        std::unique_ptr<ps1::Bus> bus[2];std::unique_ptr<ps1::Cpu> cpu[2];
        for(int k=0;k<2;k++){
            bus[k]=std::make_unique<ps1::Bus>();cpu[k]=std::make_unique<ps1::Cpu>(*bus[k]);
            auto& c=*cpu[k];
            std::mt19937 fill(seed);
            for(int i=0;i<256;i++){bus[k]->write32(0x80010000+i*4,fill());bus[k]->write32(0x1f800000+i*4,fill());}
            std::memcpy(bus[k]->ram.data()+0x80,handler,h*4);
            std::memcpy(bus[k]->ram.data()+0x1000,code,sizeof(code));
            for(int i=0;i<32;i++)c.r[i]=init[i];
            c.pc=0x80001000;c.next_pc=0x80001004;c.pending_reg=pend;c.pending_value=pend_value;c.cop0[12]=sr;
            c.jit_enabled=k==1;c.fast_run_enabled=k==1;
        }
        auto& a=*cpu[0];auto& b=*cpu[1];
        std::mt19937 sizes(seed+1);
        for(int part=0;part<40;part++){
            const uint64_t n=1+sizes()%(part&1?61:900);
            a.run(n);b.run(n);
            const char* bad=nullptr;
            if(a.r!=b.r)bad="registers";
            else if(a.pc!=b.pc||a.next_pc!=b.next_pc||a.delay_slot!=b.delay_slot||a.branch_taken!=b.branch_taken)bad="pc";
            else if(a.hi!=b.hi||a.lo!=b.lo||a.cop0!=b.cop0)bad="hi/lo/cop0";
            else if(a.pending_reg!=b.pending_reg||a.pending_value!=b.pending_value)bad="pending load";
            else if(a.instructions!=b.instructions)bad="count";
            else if(bus[0]->ram!=bus[1]->ram||bus[0]->scratch!=bus[1]->scratch)bad="memory";
            else if(std::memcmp(a.trace.data(),b.trace.data(),sizeof(a.trace)))bad="trace";
            else if(bus[0]->watch_total!=bus[1]->watch_total)bad="watch";
            else for(uint32_t t=0x1f801100;t<0x1f801130;t+=16)if(bus[0]->read32(t)!=bus[1]->read32(t))bad="timer ticks";
            if(bad){std::printf("load/store run %d part %d: %s\n",run,part,bad);return false;}
        }
        if(b.jit)native+=b.jit->executed;
    }
    std::printf("load/store: native=%llu\n",(unsigned long long)native);
    return native>1000000;
}
int main(){
    if(!load_delay_directed_tests()){std::printf("FAIL load delay\n");return 1;}
    if(!self_modify_directed_test()){std::printf("FAIL self-modify\n");return 1;}
    if(!irq_timing_test()){std::printf("FAIL irq timing\n");return 1;}
    if(!load_store_random_tests()){std::printf("FAIL load/store\n");return 1;}
    if(!divide_and_cache_tests()){std::printf("FAIL div/cache\n");return 1;}
    std::mt19937 g(1);
    const unsigned ops[]={0,2,3,4,6,7,16,17,18,19,24,25,26,27,33,35,36,37,38,39,42,43};
    uint64_t native=0;double time[2]={};
    for(int run=0;run<3000;run++){
        uint32_t code[64];
        for(int i=0;i<62;i++){
            const uint32_t x=g(),regs=x&0x03ffffc0u;
            code[i]=g()&1?regs|ops[g()%22]:((9+g()%7)<<26)|(x&0x03ffffffu);
        }
        for(int i=0;i<48;i++)if(g()%7==0){ // forward branches, J, JAL
            const unsigned kind=2+g()%6;
            code[i]=kind<4?(kind<<26)|((0x1000+4*(i+2+g()%3))>>2):(kind<<26)|(g()&0x03ff0000u)|(1+g()%3);
        }
        for(int i=0;i<48;i++)if(g()%11==0){const unsigned rt[]={0,1,16,17};code[i]=(1u<<26)|((g()%32)<<21)|(rt[g()%4]<<16)|(1+g()%3);} // REGIMM
        code[52]=0x3C198000;code[53]=0x373910E0;code[54]=0x03200009|((g()%32)<<11); // lui/ori r25; jalr rd,r25
        code[60]=0x3C1A8000;code[61]=0x375A1000;code[62]=0x03400008;code[63]=0; // lui/ori r26; jr r26; nop
        std::unique_ptr<ps1::Bus> bus[2];std::unique_ptr<ps1::Cpu> cpu[2];
        for(int k=0;k<2;k++){
            bus[k]=std::make_unique<ps1::Bus>();cpu[k]=std::make_unique<ps1::Cpu>(*bus[k]);
            std::memcpy(bus[k]->ram.data()+0x1000,code,sizeof(code));
            cpu[k]->pc=0x80001000;cpu[k]->next_pc=0x80001004;cpu[k]->jit_enabled=k==1;
            const auto a=std::chrono::steady_clock::now();
            for(int part=0;part<20;part++){
                cpu[k]->run(997);
                if(part==9){const uint32_t w=0x24210007;std::memcpy(bus[k]->ram.data()+0x1020,&w,4);} // self-modify
            }
            time[k]+=std::chrono::duration<double>(std::chrono::steady_clock::now()-a).count();
        }
        auto& a=*cpu[0];auto& b=*cpu[1];
        if(a.r!=b.r||a.hi!=b.hi||a.lo!=b.lo||a.pc!=b.pc||a.next_pc!=b.next_pc||a.instructions!=b.instructions||std::memcmp(a.trace.data(),b.trace.data(),sizeof(a.trace))){
            std::printf("FAIL run %d\n",run);return 1;}
        if(b.jit)native+=b.jit->executed;
    }
    std::printf("PASS native=%llu interp=%.4fs jit=%.4fs\n",(unsigned long long)native,time[0],time[1]);
    return native?0:1;
}
