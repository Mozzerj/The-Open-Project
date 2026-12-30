// Compiled with the existing mission adapter. No mission API, imports or host pointers
// are visible to simulation code. Validate the entire output before publishing it.
#include "simulation.hpp"
#include <cstring>
#ifdef TOP_WASMTIME
#include <wasmtime.h>
#ifdef _MSC_VER
#pragma comment(lib,"build/wasmtime-v52.0.1-x86_64-windows-c-api/lib/wasmtime.dll.lib")
#endif
#endif
namespace top::range::sim {
namespace {
struct Javascript final:Kernel {
    JSRuntime* rt=JS_NewRuntime();
    JSContext* ctx{};
    JSValue fn=JS_UNDEFINED,array=JS_UNDEFINED,buffer=JS_UNDEFINED;
    size_t capacity{};
    std::string name;
    using Clock=std::chrono::steady_clock;
    Clock::time_point deadline;
    ~Javascript(){
        if(ctx){JS_FreeValue(ctx,fn);JS_FreeValue(ctx,array);JS_FreeValue(ctx,buffer);JS_FreeContext(ctx);}
        if(rt) JS_FreeRuntime(rt);
    }
    void fail(const char* reason){
        throw std::runtime_error(name+" "+reason);
    }
    void init(const Program& p){
        name=p.id;
        if(!rt)throw std::bad_alloc{};
        JS_SetMemoryLimit(rt,4*1024*1024);
        JS_SetMaxStackSize(rt,192*1024);
        JS_SetCanBlock(rt,false);
        deadline=Clock::now()+std::chrono::milliseconds(100);
        JS_SetInterruptHandler(rt,[](JSContext*,void* ptr){
            return int(Clock::now()>static_cast<Javascript*>(ptr)->deadline);
        },this);
        ctx=JS_NewContext(rt);
        if(!ctx)throw std::bad_alloc{};
        std::string src="\"use strict\";delete globalThis.Date;delete Math.random;delete globalThis.performance;delete globalThis.WebAssembly;delete globalThis.SharedArrayBuffer;("+p.source+"\n)";
        fn=JS_Eval(ctx,src.c_str(),src.size(),name.c_str(),JS_EVAL_TYPE_GLOBAL);
        if(JS_IsException(fn))fail("parse error or initialisation budget exceeded");
        if(!JS_IsFunction(ctx,fn)||JS_IsJobPending(rt))fail("expected a synchronous JavaScript function expression");
    }
    void run(std::span<Row> rows) override {
        JS_UpdateStackTop(rt);
        deadline=Clock::now()+std::chrono::milliseconds(10);
        if(rows.size()>capacity){
            JS_FreeValue(ctx,array);JS_FreeValue(ctx,buffer);buffer=JS_UNDEFINED;
            auto n=JS_NewInt32(ctx,int(rows.size()*8));
            array=JS_NewTypedArray(ctx,1,&n,JS_TYPED_ARRAY_FLOAT64);
            if(JS_IsException(array))fail("batch allocation failed");
            buffer=JS_GetTypedArrayBuffer(ctx,array,nullptr,nullptr,nullptr);
            capacity=rows.size();
        }
        auto data=[&](){
            size_t bytes=0;
            auto ptr=JS_GetArrayBuffer(ctx,&bytes,buffer);
            if(!ptr || bytes!=capacity*sizeof(Row))fail("invalid or detached buffer");
            return ptr;
        };
        auto ptr=data();
        std::memcpy(ptr,rows.data(),rows.size_bytes());
        std::memset(ptr+rows.size_bytes(),0,(capacity-rows.size())*sizeof(Row));
        JSValue args[]={array,JS_NewInt32(ctx,int(rows.size()))};
        auto ret=JS_Call(ctx,fn,JS_UNDEFINED,2,args);
        bool ok=JS_IsUndefined(ret)&&!JS_IsJobPending(rt);
        JS_FreeValue(ctx,ret);
        if(!ok) fail(Clock::now()>deadline?"batch budget exceeded":"batch threw, returned a value or queued asynchronous work");
        std::memcpy(rows.data(),data(),rows.size_bytes());
    }
};
#ifdef TOP_WASMTIME
struct Wasm final:Kernel {
    wasmtime_store_t* store{};
    wasmtime_context_t* ctx{};
    wasmtime_extern_t memory{},function{};
    std::string name;
    ~Wasm(){if(store)wasmtime_store_delete(store);}
    void checked(wasmtime_error_t* error,wasm_trap_t* trap){
        if(!error && !trap)return;
        wasm_name_t message;
        if(error){wasmtime_error_message(error,&message);wasmtime_error_delete(error);}
        else wasm_trap_message(trap,&message);
        if(trap)wasm_trap_delete(trap);
        auto why=std::string(message.data,std::min<size_t>(message.size,384));
        wasm_name_delete(&message);
        throw std::runtime_error(name+" "+why);
    }
    void init(const Program& p){
        name=p.id;
        static const auto engine=[]{
            auto cfg=wasm_config_new();
            wasmtime_config_consume_fuel_set(cfg,true);
            wasmtime_config_memory_reservation_set(cfg,1048576);
            wasmtime_config_memory_reservation_for_growth_set(cfg,0);
            wasmtime_config_parallel_compilation_set(cfg,false);
            wasmtime_config_wasm_relaxed_simd_deterministic_set(cfg,true);
            wasmtime_config_cranelift_nan_canonicalization_set(cfg,true);
            wasmtime_config_wasm_threads_set(cfg,false);
            return std::unique_ptr<wasm_engine_t,decltype(&wasm_engine_delete)>(wasm_engine_new_with_config(cfg),wasm_engine_delete);
        }();
        store=wasmtime_store_new(engine.get(),nullptr,nullptr);
        ctx=wasmtime_store_context(store);
        wasmtime_store_limiter(store,1048576,256,1,1,1);
        wasmtime_module_t* module=nullptr;
        checked(wasmtime_module_new(engine.get(),reinterpret_cast<const uint8_t*>(p.source.data()),p.source.size(),&module),nullptr);
        std::unique_ptr<wasmtime_module_t,decltype(&wasmtime_module_delete)> guard(module,wasmtime_module_delete);
        checked(wasmtime_context_set_fuel(ctx,100000),nullptr);
        wasmtime_instance_t instance;
        wasm_trap_t* trap=nullptr;
        auto err=wasmtime_instance_new(ctx,module,nullptr,0,&instance,&trap);
        checked(err,trap);
        if(!wasmtime_instance_export_get(ctx,&instance,"memory",6,&memory)||memory.kind!=WASMTIME_EXTERN_MEMORY||
           !wasmtime_instance_export_get(ctx,&instance,"update",6,&function)||function.kind!=WASMTIME_EXTERN_FUNC)
            throw std::runtime_error(name+" expected memory and update exports");
    }
    void run(std::span<Row> rows) override {
        if(rows.size_bytes()>wasmtime_memory_data_size(ctx,&memory.of.memory))throw std::runtime_error(name+" insufficient linear memory");
        std::memcpy(wasmtime_memory_data(ctx,&memory.of.memory),rows.data(),rows.size_bytes());
        checked(wasmtime_context_set_fuel(ctx,20000+rows.size()*1500),nullptr);
        wasmtime_val_t n{};n.kind=WASMTIME_I32;n.of.i32=int32_t(rows.size());
        wasm_trap_t* trap=nullptr;
        auto err=wasmtime_func_call(ctx,&function.of.func,&n,1,nullptr,0,&trap);
        checked(err,trap);
        std::memcpy(rows.data(),wasmtime_memory_data(ctx,&memory.of.memory),rows.size_bytes());
    }
};
#endif
}
std::unique_ptr<Kernel> open(const Program& p){
    if(!p.wasm){auto js=std::make_unique<Javascript>();js->init(p);return js;}
#ifdef TOP_WASMTIME
    auto wasm=std::make_unique<Wasm>();wasm->init(p);return wasm;
#else
    throw std::runtime_error(p.id+" needs the Wasmtime runtime");
#endif
}
}
