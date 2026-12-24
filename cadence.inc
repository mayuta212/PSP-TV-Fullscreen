/* Only the hook records requests, under its existing short critical section.
 * First 32 transitions only. No formatting, file I/O or waits here. */
typedef struct {uint32_t t,kind,addr,stride,format,sync,seq;} Transition;
static volatile Transition events_log[32];
static volatile unsigned event_count,zero_count,resumes,prev_stamp;
static volatile uint64_t gap_sum;
static volatile unsigned gaps[6],gap_max,gap_n,measuring;
static void transition(unsigned t,unsigned kind,unsigned a,unsigned bw,unsigned fmt,unsigned sync){
 unsigned i=event_count++;
 if(i<N(events_log)){
  volatile Transition *e=&events_log[i];
  e->t=t;e->kind=kind;e->addr=a;e->stride=bw;e->format=fmt;e->sync=sync;e->seq=flips;
 }
}
static void cadence(unsigned t){
 if(prev_stamp){
  unsigned dt=t-prev_stamp;
  gap_n++;gap_sum+=dt;if(dt>gap_max)gap_max=dt;
  gaps[dt<12000?0:dt<21000?1:dt<29000?2:dt<38000?3:dt<55000?4:5]++;
 }
 prev_stamp=t;
}
static void report_cadence(void){
 uint32_t counts[]={zero_count,resumes,event_count,gap_n,mean_us(gap_sum,gap_n),gap_max};
 line("PACE zeroStride resumes transitions n mean_us max_us",counts,N(counts));
 uint32_t bins[]={gaps[0],gaps[1],gaps[2],gaps[3],gaps[4],gaps[5]};
 line("REQUEST_GAPS_US lt12000 lt21000 lt29000 lt38000 lt55000 rest",bins,N(bins));
 for(unsigned i=0;i<event_count&&i<N(events_log);i++){
  const volatile Transition *e=&events_log[i];
  uint32_t v[]={e->t,e->kind,e->addr,e->stride,e->format,e->sync,e->seq};
  line("TRANSITION us kind addr bw fmt sync priorFlips",v,N(v));
 }
}
