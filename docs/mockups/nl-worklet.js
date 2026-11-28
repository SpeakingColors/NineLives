/* Nine Lives lookahead limiter: sees each peak a few ms before it arrives, so the gain moves smoothly instead of chopping the wave */
class NLLimiter extends AudioWorkletProcessor{
 static get parameterDescriptors(){return[{name:'thr',defaultValue:1,minValue:0.01,maxValue:4,automationRate:'k-rate'},{name:'rel',defaultValue:0.08,minValue:0.005,maxValue:2,automationRate:'k-rate'}]}
 constructor(o){super();const look=(o.processorOptions&&o.processorOptions.look)||0.005,N=this.N=Math.max(8,Math.round(look*sampleRate));
  this.d0=new Float32Array(N);this.d1=new Float32Array(N);this.gq=new Float32Array(N).fill(1);this.rq=new Float32Array(N).fill(1);this.rsum=N;this.dq=new Float64Array(N+1);this.h=0;this.t=0;this.i=0;this.n=0;this.r=1;this.mn=1;this.c=0}
 process(ins,outs,p){const inp=ins[0],out=outs[0];if(!inp||!inp.length)return true;const L=inp[0],R=inp[1]||inp[0],oL=out[0],oR=out[1]||out[0],N=this.N,M=N+1,thr=p.thr[0],rc=1-Math.exp(-1/(p.rel[0]*sampleRate)),gq=this.gq,dq=this.dq,rq=this.rq;
  for(let s=0;s<L.length;s++){const a=Math.abs(L[s]),b=Math.abs(R[s]),pk=a>b?a:b,g=pk>thr?thr/pk:1,n=this.n,i=this.i;gq[n%N]=g;
   while(this.t!==this.h&&gq[dq[(this.t-1+M)%M]%N]>=g)this.t=(this.t-1+M)%M;dq[this.t]=n;this.t=(this.t+1)%M;if(dq[this.h]<=n-N)this.h=(this.h+1)%M;
   const m=gq[dq[this.h]%N];this.r=m<this.r?m:this.r+(m-this.r)*rc;this.rsum+=this.r-rq[i];rq[i]=this.r;
   const sg=Math.min(1,this.rsum/N),j=(i+1)%N;oL[s]=this.d0[j]*sg;oR[s]=this.d1[j]*sg;this.d0[i]=L[s];this.d1[i]=R[s];this.i=j;this.n=n+1;if(sg<this.mn)this.mn=sg}
  this.c+=L.length;if(this.c>=1024){let x=0;for(let k=0;k<N;k++)x+=rq[k];this.rsum=x;this.port.postMessage(this.mn);this.mn=1;this.c=0}
  return true}}
registerProcessor('nl-limiter',NLLimiter);
