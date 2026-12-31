#pragma once
#include "engine.h"
#include "motion/weapon.hpp"
#include "motion/hilt.hpp"
#include <wrl/client.h>

namespace engine {
class GripFit {
    using Vertex=ki_motion::HiltVertex;
    using Buffer=Microsoft::WRL::ComPtr<ID3D11Buffer>;
    struct Binding {
        Address object=0;
        unsigned bytes=0;
        bool same(const Binding& b)const{return object==b.object&&bytes==b.bytes;}
    };
    // Only accept the two attachments belonging exclusively to this player.
    // One model manager reference plus the object's two child references.
    static Binding find(Address p,unsigned slot){
        auto owner=ref(p,0x690+slot*8);
        if(!owner||ref(owner,0x168)!=p||!game.matches(ref(owner),game.type->CActWeapon))return {};
        auto obj=ref(owner,0xa0),a=ref(obj,0x30),b=ref(obj,0x38);
        if(!game.matches(ref(a),0x692878)||!game.matches(ref(b),0x692878)||
           ref(a,0x98)!=obj||ref(b,0x98)!=obj||read<unsigned>(a+0x6c)!=(slot?22u:21u))return {};
        auto model=ref(a,0x10);
        if(!game.matches(ref(model),0x644370)||ref(b,0x10)!=model||read<unsigned>(model+8)!=3)return {};
        auto array=ref(model,0x50);
        if(read<unsigned>(array)!=1||read<unsigned>(array+8)!=sizeof(Vertex))return {};
        auto stream=ref(array,16);
        if(!game.matches(ref(stream),0x630c68)||read<unsigned>(stream+8)!=1||
           read<unsigned>(stream+0x18)!=sizeof(Vertex))return {};
        auto count=read<unsigned>(stream+0x20);
        if(count<300*sizeof(Vertex)||count>1500*sizeof(Vertex)||count%sizeof(Vertex))return {};
        return {ref(stream,0x10),count};
    }
    struct Part {
        Buffer view,staging;
        std::vector<Vertex> original,adjusted,now;
        unsigned stamp()const{return ki_motion::positionOrder(original.data(),unsigned(original.size()));}
        UINT bytes()const{return UINT(original.size()*sizeof(Vertex));}
        bool readback(ID3D11DeviceContext* context,std::vector<Vertex>& data){
            context->CopyResource(staging.Get(),view.Get());
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped)))return false;
            std::memcpy(data.data(),mapped.pData,bytes());
            context->Unmap(staging.Get(),0);
            return true;
        }
        bool snapshot(ID3D11Device* device,ID3D11DeviceContext* context,Binding target,Address table){
            if(!target.object||ref(target.object)!=table)return false;
            view=reinterpret_cast<ID3D11Buffer*>(target.object);
            D3D11_BUFFER_DESC d{};view->GetDesc(&d);
            Microsoft::WRL::ComPtr<ID3D11Device> source;
            view->GetDevice(&source);
            if(source.Get()!=device||d.ByteWidth!=target.bytes||d.BindFlags!=D3D11_BIND_VERTEX_BUFFER||
               d.Usage!=D3D11_USAGE_DEFAULT||d.CPUAccessFlags||d.MiscFlags||d.StructureByteStride)return false;
            d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.BindFlags=0;
            if(FAILED(device->CreateBuffer(&d,nullptr,&staging)))return false;
            original.resize(d.ByteWidth/sizeof(Vertex));now.resize(original.size());
            return readback(context,original);
        }
        bool matches(ID3D11DeviceContext* context,const std::vector<Vertex>& data){
            return readback(context,now)&&!std::memcmp(now.data(),data.data(),bytes());
        }
        void set(ID3D11DeviceContext* context,const std::vector<Vertex>& data){
            context->UpdateSubresource(view.Get(),0,nullptr,data.data(),0,0);
        }
    } open,closed;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Binding a{},b{};
    bool updated=false;
    bool prepare(){
        Microsoft::WRL::ComPtr<ID3D11Device> device;
        if(FAILED(api->chain->GetDevice(IID_PPV_ARGS(&device))))return false;
        device->GetImmediateContext(&context);
        if(!context)return false;
        D3D11_BUFFER_DESC d{};d.BindFlags=D3D11_BIND_VERTEX_BUFFER;d.ByteWidth=a.bytes;
        Buffer sample;
        if(FAILED(device->CreateBuffer(&d,nullptr,&sample)))return false;
        auto vt=ref(Address(sample.Get()));
        if(!vt||!open.snapshot(device.Get(),context.Get(),a,vt)||!closed.snapshot(device.Get(),context.Get(),b,vt))return false;
        const auto n=unsigned(open.original.size()),m=unsigned(closed.original.size());
        if(!ki_motion::knownPair(n,open.stamp(),m,closed.stamp())){
            api->log("HILT unrecognised %u %08x %u %08x",n,open.stamp(),m,closed.stamp());return false;
        }
        open.adjusted=open.original;closed.adjusted=closed.original;
        auto left=ki_motion::fitHilt(open.adjusted.data(),n,false);
        auto right=ki_motion::fitHilt(closed.adjusted.data(),m,true);
        if(left<8||right<8)return false;
        // Both snapshots and both fitted streams exist before either upload.
        open.set(context.Get(),open.adjusted);closed.set(context.Get(),closed.adjusted);
        updated=true;
        bool ok=open.matches(context.Get(),open.adjusted)&&closed.matches(context.Get(),closed.adjusted);
        api->log("HILT fitted %u/%u vertices %u/%u bytes %u/%u verified%d",left,right,n,m,a.bytes,b.bytes,ok);
        return ok;
    }
    void clear(){
        if(updated){
            unsigned restored=0;
            for(auto* part:{&open,&closed}){
                // Do not overwrite a third party's later resource update.
                if(!part->matches(context.Get(),part->adjusted))continue;
                part->set(context.Get(),part->original);
                if(part->matches(context.Get(),part->original))++restored;
            }
            api->log("HILT restored %u/2",restored);
        }
        open={};closed={};context.Reset();updated=false;
    }
public:
    bool select(Address p){
        Binding next{},other{};
        if(p&&api->chain&&ki_motion::weapon(game,p).slot){next=find(p,0);other=find(p,2);}
        if(a.same(next)&&b.same(other))return updated;
        clear();a=next;b=other;
        if(!a.object||!b.object||a.object==b.object)return false;
        if(!prepare()){clear();api->log("HILT using standard grip");}
        return updated;
    }
};
} // namespace engine
