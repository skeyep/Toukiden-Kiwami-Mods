using System;
using System.IO;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Collections.Generic;
using System.Text;
using System.Linq;

// Original game files are only opened for reading. All output is in the private staging directory.
static partial class KZ {
    static void Must(bool ok, string message) { if (!ok) throw new InvalidDataException(message); }
    static string Hex(byte[] x) { return BitConverter.ToString(x).Replace("-", "").ToLowerInvariant(); }
    static HashAlgorithm NewHash() { return new SHA256Cng(); }
    static string Hash(string p) {
        using (var s = new FileStream(p, FileMode.Open, FileAccess.Read, FileShare.Read, 1048576, FileOptions.SequentialScan))
        using (var h = NewHash()) {
            byte[] b = new byte[1048576];
            int n;
            while ((n = s.Read(b, 0, b.Length)) != 0) h.TransformBlock(b, 0, n, null, 0);
            h.TransformFinalBlock(b, 0, 0);
            return Hex(h.Hash);
        }
    }
    static string Digest(byte[] b) { using (var h = NewHash()) return Hex(h.ComputeHash(b)); }
    static byte[] Load(Stream src, int size) {
        byte[] b = new byte[size];
        int n, i=0;
        while (i<size) {
            n=src.Read(b,i,size-i);
            if (n<=0) throw new EndOfStreamException("文件提前结束。Truncated input.");
            i+=n;
        }
        return b;
    }
    static long Align(long pos, int step) { return ((pos+step-1)/step)*step; }
    static uint Adler(byte[] raw, int start, int count) {
        uint a=1,b=0;
        int end=start+count;
        while(start<end) {
            int stop=Math.Min(start+5552,end);
            while(start<stop) {a+=raw[start++];b+=a;}
            a%=65521;b%=65521;
        }
        return (b<<16)|a;
    }
    static byte[] Unpack(byte[] data,int step,int length) {
        if (step==0) { Must(data.Length==length,"资源长度不符。Bad resource length.");return data; }
        int count=(length+step-1)/step;
        Must(BitConverter.ToInt32(data,0)==step && BitConverter.ToInt32(data,4)==count &&
             BitConverter.ToInt32(data,8)==length,"压缩资源头部不符。Invalid LINKDATA header.");
        byte[] x=new byte[length];
        int p=(int)Align(12+count*4,128);
        for(int i=0;i<count;i++) {
            int size=BitConverter.ToInt32(data,12+4*i);
            int pos=step*i,n=Math.Min(step,length-pos);
            Must(size>0 && size<=data.Length-p,"无效资源块。Bad block size.");
            if(size>=10 && BitConverter.ToInt32(data,p)==size-4 && data[p+4]==120) {
                using(var ms=new MemoryStream(data,p+6,size-10,false))
                using(var z=new DeflateStream(ms,CompressionMode.Decompress)) {
                    int end=pos+n,here=pos;
                    while(here<end) {
                        int k=z.Read(x,here,end-here);
                        Must(k>0,"资源解压失败。Truncated stream.");here+=k;
                    }
                    Must(z.ReadByte()<0,"资源大小不符。Unexpected block length.");
                }
                uint adler=Adler(x,pos,n);
                for(int j=0;j<4;j++) Must((byte)(adler>>(j*8))==data[p+size-1-j],"资源校验失败。Bad block checksum.");
            } else {
                Must(size==n,"无效原始数据。Invalid raw block.");
                Buffer.BlockCopy(data,p,x,pos,n);
            }
            p=(int)Align(p+size,128);
        }
        Must(p==data.Length,"资源偏移不符。Invalid alignment.");return x;
    }
    static byte[] Pack(byte[] x,int step) {
        if (step==0) return x;
        using(var ms=new MemoryStream())
        using(var bw=new BinaryWriter(ms)) {
            int count=(x.Length+step-1)/step;
            bw.Write(step);bw.Write(count);bw.Write(x.Length);
            ms.SetLength(Align(12+count*4,128));
            for(int i=0;i<count;i++) {
                int start=i*step,len=Math.Min(step,x.Length-start);
                byte[] bytes;
                using(var buffer=new MemoryStream()) {
                    using(var z=new DeflateStream(buffer,CompressionLevel.Optimal,true)) z.Write(x,start,len);
                    bytes=buffer.ToArray();
                }
                long at=ms.Length;ms.Position=at;
                if(bytes.Length+10<len) {
                    bw.Write(bytes.Length+6);bw.Write((byte)120);bw.Write((byte)156);
                    bw.Write(bytes);
                    uint chk=Adler(x,start,len);
                    for(int j=3;j>=0;j--) bw.Write((byte)(chk>>(8*j)));
                } else bw.Write(x,start,len);
                int size=(int)(ms.Length-at);
                ms.Position=12+4*i;bw.Write(size);
                ms.SetLength(Align(ms.Length,128));
            }
            return ms.ToArray();
        }
    }
    static long At(byte[] index, int id, int col) { return BitConverter.ToInt64(index,32*id+8*col); }
    static void Put(byte[] index, int id, int col,long val) { Buffer.BlockCopy(BitConverter.GetBytes(val),0,index,32*id+8*col,8); }
    // Stream the XOR for uncompressed resources. Never hold the 204-MiB tutorial atlas in memory.
    static void Apply(string patch, string output, byte[] index) {
        using(var f=new FileStream(output,FileMode.Open,FileAccess.ReadWrite,FileShare.None,1048576))
        using(var file=new FileStream(patch,FileMode.Open,FileAccess.Read,FileShare.Read,1048576))
        using(var src=new GZipStream(file,CompressionMode.Decompress))
        using(var reader=new BinaryReader(src)) {
            Must(Encoding.ASCII.GetString(reader.ReadBytes(8))=="KZLD0003" && reader.ReadInt32()==SlotDigests.Count,
                  "补丁格式不符。Wrong patch format.");
            int prev=-1;
            for(int slot=0;slot<SlotDigests.Count;slot++) {
                int id=reader.ReadInt32();long at=reader.ReadInt64();
                int length=reader.ReadInt32(),size=reader.ReadInt32(),step=reader.ReadInt32();
                string oldHash=Hex(reader.ReadBytes(32)),newHash=Hex(reader.ReadBytes(32));
                Must(id>prev && SlotDigests.ContainsKey(id) && newHash==SlotDigests[id] && 
                     at==At(index,id,0) && length==At(index,id,1) && size==At(index,id,2) &&
                     (step==0?0:1)==At(index,id,3) && length>0 && at>=0 && size<=f.Length-at,
                     "资源表不符。Unexpected archive entry "+id);
                prev=id;
                using(var hash=NewHash()) {
                    for(int offset=0;offset<length;) {
                        int n=step==0?Math.Min(1048576,length-offset):length;
                        f.Position=at+offset;
                        byte[] x=Unpack(Load(f,step==0?n:size),step,n);
                        hash.TransformBlock(x,0,n,null,0);
                        byte[] delta=Load(src,n);
                        for(int i=0;i<n;i++)x[i]^=delta[i];
                        if (step==0) {
                            f.Position=at+offset;f.Write(x,0,x.Length);
                        } else {
                            byte[] record=Pack(x,step);
                            long end=Align(f.Length,256);
                            Must(end+record.Length<0x100000000L,"资源包超出游戏寻址上限。Archive too large.");
                            f.Position=end;f.Write(record,0,record.Length);
                            Put(index,id,0,end);Put(index,id,2,record.Length);
                        }
                        offset+=n;
                    }
                    hash.TransformFinalBlock(new byte[0],0,0);
                    Must(Hex(hash.Hash)==oldHash,"原始资源与支持的版本不同。Original slot mismatch "+id);
                }
            }
            Must(src.ReadByte()==-1,"补丁尾部异常。Unexpected patch data.");
            f.Flush(true);
        }
    }
    static void Readback(string bin,byte[] index) {
        using(var f=new FileStream(bin,FileMode.Open,FileAccess.Read,FileShare.Read,1048576)) {
            foreach(var rec in SlotDigests) {
                int n=rec.Key;
                long position=At(index,n,0);
                int length=checked((int)At(index,n,1)),size=checked((int)At(index,n,2));
                f.Position=position;
                string digest;
                if (At(index,n,3)==0) {
                    Must(length==size,"长度不符。Slot length "+n);
                    using(var hash=NewHash()) {
                        for(int remain=size;remain>0;) {
                            byte[] buf=Load(f,Math.Min(1048576,remain));
                            hash.TransformBlock(buf,0,buf.Length,null,0);
                            remain-=buf.Length;
                        }
                        hash.TransformFinalBlock(new byte[0],0,0);digest=Hex(hash.Hash);
                    }
                } else {
                    var data=Load(f,size);
                    digest=Digest(Unpack(data,BitConverter.ToInt32(data,0),length));
                }
                Must(digest==rec.Value,"安装后回读校验失败。Resource verification failed "+n);
            }
        }
    }
}
