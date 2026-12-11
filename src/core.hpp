#pragma once
#include <memory>
#include <array>
#include "gpu.hpp"
#include "gte.hpp"
#include "mdec.hpp"
#include "spu.hpp"
#include "timers.hpp"
#include "cdrom.hpp"
#include "sio.hpp"
#include "cpu_profile_simple.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace ps1 {
struct Bus {
    static constexpr uint32_t watched_byte=0x1f0066;
    struct WatchWrite {uint64_t clock=0,instruction=0;uint32_t pc=0,opcode=0,address=0;uint8_t before=0,after=0,width=0;int dma=-1;bool cpu=false;};
    std::array<WatchWrite,16> watch_writes{};uint64_t watch_total=0;
    uint32_t writer_pc=0,writer_opcode=0;uint64_t writer_instruction=0;
    bool writer_cpu=false;int writer_dma=-1;
    void watch_ram_write(uint32_t address,uint32_t value,unsigned width);
    std::string watch_diagnostic()const;
    bool direct_exe_boot=false; // diagnostic guard only for a directly loaded EXE
    mutable Gpu gpu;
    mutable Mdec mdec;
    mutable std::array<Sio,2> sio{};
    Spu spu;
    mutable Cdrom cd;
    mutable std::array<Timer,3> timers{};
    uint16_t previous_irq_lines=0;
    uint64_t irq0_latch_requests=0,irq0_latch_edges=0,irq0_ack_writes=0,irq0_ack_clears=0;
    void sample_irq_lines();
    void tick_timers(CpuProfileCounters* profile=nullptr);
    void tick_timers_batch(unsigned count);
    // Bulk advance of 'count' ticks that the caller already knows to be quiet (devices_quiet() holds and count <= the
    // quiet_span at the moment they began). Same state change as tick_timers_batch(count) takes in that case, without
    // recomputing devices_quiet()/quiet_span(). Used by Cpu::run for side-effect-free MMIO reads.
    void advance_quiet_known(unsigned count);
    bool devices_quiet()const;
    unsigned quiet_span(unsigned limit)const;
    template<bool Quiet> bool tick_impl(CpuProfileCounters* profile);
    std::array<uint32_t,9> memory_control{};
    uint32_t ram_control=0,cache_control=0;
    uint16_t irq_status=0,irq_mask=0;
    uint8_t post=0;
    std::string tty;
    void append_tty(char c);
    bool boot_io_read(uint32_t address,uint8_t& value) const;
    bool boot_io_write(uint32_t address,uint8_t value);
    struct DmaChannel {uint32_t address=0,block=0,control=0,remaining=0,mdec_base=0,chop_wait=0;uint64_t chop_bursts=0;bool active=false;};
    std::array<DmaChannel,7> dma{};
    uint32_t dpcr=0x07654321,dicr=0;
    void update_dma_irq();
    void dma_complete(unsigned channel);
    uint64_t dma_words=0;
    struct CdDmaTrace {uint64_t clock=0;uint32_t lba=0,address=0,words=0,checksum=0;std::array<uint32_t,4> sample{};};
    std::array<CdDmaTrace,32> cd_dma_history{};
    uint64_t cd_dma_transfers=0;
    bool dma_read(uint32_t address,uint32_t& value) const;
    bool dma_write(uint32_t address,uint32_t value);
    bool dma_subword_write(uint32_t address,uint32_t value,unsigned width);
    void run_dma(unsigned channel);
    std::vector<uint8_t> ram = std::vector<uint8_t>(2*1024*1024);
    std::array<uint8_t,1024> scratch{};
    std::vector<uint8_t> bios = std::vector<uint8_t>(512*1024);
    uint8_t read8(uint32_t a) const;
    uint16_t read16(uint32_t a) const;
    uint32_t read32(uint32_t a) const;
    void write8(uint32_t a,uint8_t v);
    void write16(uint32_t a,uint16_t v);
    void write32(uint32_t a,uint32_t v);
    void load_bios(const std::string& path);
};
struct CpuDebugOptions {
    bool profiler_enabled=false;
    unsigned profile_sample_interval=4096;
    bool instruction_trace_enabled=false;
    unsigned trace_buffer_size=128;
    bool break_on_reserved_instruction=false;
    bool break_on_cpu_exception=false;
    bool pc_breakpoint_enabled=false;
    uint32_t pc_breakpoint_address=0;
    bool diagnostic_logging=false;
};
enum class CpuDebugBreakReason : uint8_t {None,ProgramCounter,ReservedInstruction,CpuException};
class Jit;
struct Cpu {
    static constexpr unsigned minimum_profile_sample_interval=64;
    static constexpr unsigned maximum_profile_sample_interval=65536;
    static constexpr unsigned minimum_trace_buffer_size=128;
    static constexpr unsigned maximum_trace_buffer_size=16384;
    Bus& bus;
    std::array<uint32_t,32> r{};
    uint32_t pc=0xbfc00000, next_pc=0xbfc00004;
    uint32_t hi=0, lo=0;
    std::array<uint32_t,32> cop0{};
    Gte gte;
    bool delay_slot=false,branch_taken=false;
    uint64_t instructions=0,interrupts=0,irq0_exceptions=0,reserved_exceptions=0;
    uint32_t last_reserved_pc=0,last_reserved_opcode=0;
    uint64_t bios_calls=0;
    uint32_t last_bios_vector=0,last_bios_function=0,last_bios_return=0;
    std::array<uint32_t,4> last_bios_args{};
    struct Trace {uint32_t pc=0,opcode=0,rs_value=0,rt_value=0,load_reg=0,load_value=0;};
    std::array<Trace,128> trace{};
    enum class DiagnosticKind : uint8_t {Exception,HostError};
    struct DiagnosticEvent {
        DiagnosticKind kind=DiagnosticKind::Exception;
        uint64_t instruction=0;
        uint32_t pc=0,opcode=0,status=0,cause=0,epc=0;
        uint8_t code=0;
        bool has_opcode=false,in_delay=false;
        char message[128]{};
    };
    CpuDebugOptions debug_options{};
    bool debugger_tools_active=false,pc_breakpoint_active=false,profiling_active=false,instruction_trace_active=false;
    CpuDebugBreakReason debug_break_reason=CpuDebugBreakReason::None;
    bool debug_break_pending=false,skip_pc_break_once=false;
    uint32_t debug_break_pc=0,debug_break_opcode=0,debug_break_code=0;
    CpuProfileCounters profile_counters{};
    std::vector<Trace> instruction_trace_buffer;
    uint64_t instruction_trace_total=0;
    std::array<DiagnosticEvent,64> diagnostic_history{};
    uint64_t diagnostic_total=0;
    struct FaultSnapshot {
        bool valid=false,has_opcode=false,in_delay=false;
        uint32_t code=0,pc=0,opcode=0,status=0,cause=0,epc=0;
        uint64_t instruction=0;
        std::array<uint32_t,32> registers{},gte_data{},gte_control{};
        std::array<Trace,128> trace{};
    } first_fault;
    bool bios_system_error=false;
    std::string failure_summary()const;
    std::string diagnostic() const;
    unsigned pending_reg=0;
    uint32_t pending_value=0;
    // Batched run path (Cpu::run). Device ticks of plain RAM/scratchpad instructions are accumulated while every
    // device is quiet (Bus::quiet_span) and applied in bulk before anything can observe them.
    bool jit_enabled=false;          // x86-64 ALU/LW/SW block JIT, used inside run_fast
    std::shared_ptr<Jit> jit;
    bool fast_run_enabled=true;      // false: run() is just a loop over step()
    bool defer_exit=false;           // set by a step that had to synchronise devices (MMIO access)
    unsigned deferred_ticks=0;       // device ticks owed by already executed instructions; 0 outside run()
    unsigned quiet_left=0;           // inside a deferral phase: ticks still guaranteed quiet, not counting deferred_ticks
    struct RunStats {uint64_t exact=0,deferred=0,phases=0,syncs=0,pure_syncs=0,fast=0,idle_skipped=0;} run_stats;
    bool idle_skip_enabled=true;     // false: run_fast interprets every iteration of wait loops
    bool fast_path_enabled=true;     // false: deferral phases use step_impl for every instruction (reference behaviour)
    // Lean loop for plain instructions inside a deferral phase (see Cpu::run_fast). Returns how many instructions it executed.
    uint64_t run_fast(uint64_t budget);
    explicit Cpu(Bus& b):bus(b){}
    // Executes up to max_instructions step()s and returns how many were executed. Stops early after a BIOS
    // SystemError or a debugger break. Architectural state is identical to calling step() the same number of times.
    uint64_t run(uint64_t max_instructions);
    void flush_deferred_ticks();
    bool configure_debug(const CpuDebugOptions& options,std::string& error);
    const CpuDebugOptions& debug_configuration()const noexcept{return debug_options;}
    std::size_t instruction_trace_records()const noexcept;
    std::size_t diagnostic_event_records()const noexcept;
    std::string instruction_trace_export_text()const;
    std::string diagnostic_log_text()const;
    std::string debug_break_description()const;
    void resume_from_debug_break()noexcept;
    void record_diagnostic_error(const char* message)noexcept;
    void reset(uint32_t entry=0xbfc00000);
    void step();
    template<bool Profile,bool Defer=false> void step_impl();
    void raise_debug_break(uint32_t ip,uint32_t opcode,CpuDebugBreakReason reason,unsigned code);
    void raise_exception(uint32_t ip,uint32_t fetched_opcode,bool has_opcode,bool in_delay,bool taken_delay,uint32_t delay_target,unsigned code,unsigned coprocessor,bool debug);
};
void load_exe(Bus& bus,Cpu& cpu,const std::vector<uint8_t>& bytes);
void boot_disc(Bus& bus,Cpu& cpu,bool direct);
void boot_bios(Bus& bus,Cpu& cpu,const std::vector<uint8_t>& image);
void install_demo(Bus& bus);
void install_spu_demo(Bus& bus);
}
