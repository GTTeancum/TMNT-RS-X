/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Offline, zero-write actual GPU source memory planner. No GPU/TCR semantics changed. */
#include "crop-authority.inl"
typedef struct {unsigned texture,nx,ny;bool swap;Nv2Draw uv;} PlanDraw;
typedef struct {WCrop box;bool used;TxWindow resident,small;unsigned bytes;} PlanSheet;
typedef struct { PlanDraw d[M_DRAWS];PlanSheet t[RC_TEXTURES];unsigned n,fail,nonbinary,palUpper; } Plan;
static Plan plans[4];
static unsigned pages(unsigned b){return (b+4095u)&~4095u;}
static bool windowEqual(TxWindow p,TxWindow q){return p.x==q.x&&p.y==q.y&&p.w==q.w&&p.h==q.h;}
static bool cropPass(const Plan *p,unsigned k,const C3D_Tex*t,TxWindow q){
    const WCrop b=p->t[k].box;
    if(t->fmt!=GPU_L8||!q.w||b.x0<q.x||b.y0<q.y||b.x1>=q.x+q.w||b.y1>=q.y+q.h)return false;
    for(unsigned i=0;i<p->n;i++){
        const PlanDraw*d=p->d+i;
        if(d->texture!=k)continue;
        const bool s=d->swap;float u0,u1,v0,v1;
        if(!tmxWindowAxis(d->nx,s?t->height:t->width,s?q.y:q.x,s?q.h:q.w,d->uv.u0,d->uv.u1,&u0,&u1)||
           !tmxWindowAxis(d->ny,s?t->width:t->height,s?q.x:q.y,s?q.w:q.h,d->uv.v0,d->uv.v1,&v0,&v1))return false;
    }
    return true;
}
static bool binarySmall(const C3D_Tex*t){
    if(t->fmt!=GPU_RGBA4&&t->fmt!=GPU_RGBA5551)return true;
    uint32_t colors[256];unsigned n=0;
    for(unsigned y=0;y<t->height;y++)for(unsigned x=0;x<t->width;x++){
        uint32_t c=textureColor(t->data,t->fmt,tiledY(y,t->width)+tiledX(x),NULL);
        const unsigned a=c>>24;if(a&&a!=255)return false;
        unsigned i=0;while(i<n&&colors[i]!=c)i++;
        if(i==n){if(n==256)return false;colors[n++]=c;}
    }
    return true;
}
static void framePlan(MNative*f,Plan*p){
    for(unsigned i=0;i<f->n;i++){
        const ReplayOp*o=f->op+i;RcDraw a;RcState b;
        memcpy(&a,o->p,sizeof a);memcpy(&b,o->q,sizeof b);
        if(a.w<=0||a.h<=0||!(b.z_mask&(GPU_WRITE_COLOR|GPU_WRITE_DEPTH)))continue;
        if(a.angle||!allSolid(&a.tint)){p->fail++;continue;}
        Draw d={.uv=a.uv,.tint=a.tint,.left=a.left,.top=a.top,.w=a.w,.h=a.h,.angle=a.angle,.cx=a.cx,.cy=a.cy,.z=a.z,.color=a.color,.flipX=a.flip_x,.flipY=a.flip_y};
        float bx,by,ex,ey;bounds(&d,1.f,0.f,&bx,&by,&ex,&ey);
        int l=clipFrom(bx,400),h=clipFrom(ex,400),y=clipFrom(by,240),e=clipFrom(ey,240);
        if(l>=h||y>=e)continue;
        PlanDraw*g=p->d+p->n++;g->texture=a.texture;g->nx=h-l;g->ny=e-y;g->swap=a.uv.top<a.uv.bottom;
        if(a.texture==UINT32_MAX){p->palUpper++;continue;}
        C3D_Tex*t=f->tex+a.texture;PlanSheet *s=p->t+a.texture;
        if(o->flags!=GPU_NEAREST||((t->fmt==GPU_L4||t->fmt==GPU_L8)&&!o->value)){p->fail++;continue;}
        if(t->fmt!=GPU_A8)p->palUpper++;
        WCrop uv;
        if(!wcoords(&d,t,l,h,y,e,&g->uv,&uv)){p->fail++;continue;}
        if(!s->used){s->used=true;s->box=uv;p->nonbinary+=!binarySmall(t);}
        else{
            if(uv.x0<s->box.x0)s->box.x0=uv.x0;
            if(uv.y0<s->box.y0)s->box.y0=uv.y0;
            if(uv.x1>s->box.x1)s->box.x1=uv.x1;
            if(uv.y1>s->box.y1)s->box.y1=uv.y1;
        }
    }
    for(unsigned j=0;j<f->nt;j++)if(p->t[j].used){
        PlanSheet*s=p->t+j;C3D_Tex*t=f->tex+j;const WCrop b=s->box;
        TxWindow w;
        if(t->fmt==GPU_L8&&tmxWindowFit(b.x0,b.x1,b.y0,b.y1,t->width,t->height,&w)&&
           pages(w.w*w.h)*2<=pages((unsigned)t->width*t->height)&&cropPass(p,j,t,w))s->small=w;
    }
}
static int cropMain(int n,char **v){
    if(n!=6)return 2;
    for(unsigned j=0;j<4;j++)if(!loadNative(mFrames+j,v[j+2])||
       (j&&mFrames[j].frame!=mFrames[j-1].frame+1))return 3;
    for(unsigned j=0;j<4;j++)framePlan(mFrames+j,plans+j);
    puts("frame,cmds,palette_slots_upper,uv_or_fmt_failures,nonbinary_truecolor,whole_bytes,min_exact_window_policy_bytes,best6_pressure_bytes,warm_previous_residency_bytes,previous_and_current_pinned_bytes,reusable_bytes,miss_bytes,projected_cold_window_count,reused_count");
    for(unsigned j=0;j<4;j++){
        MNative*f=mFrames+j,*prior=j?f-1:NULL;Plan*p=plans+j,*old=j?p-1:NULL;
        unsigned whole=0,minimum=0,pressure=0,prev=0,reuse=0,both=0,chosen=0,matches=0,warm=0;
        unsigned savings[RC_TEXTURES]={0};bool credited[RC_TEXTURES]={0};
        for(unsigned z=0;z<f->nt;z++)if(p->t[z].used){
            PlanSheet*s=p->t+z;C3D_Tex*t=f->tex+z;
            const unsigned base=pages((unsigned)t->width*t->height);
            whole+=base;
            const unsigned sub=s->small.w?pages(s->small.w*s->small.h):base;
            minimum+=sub;chosen+=(sub<base);
            savings[z]=txwSavings(base,sub);
            s->resident=s->small;
            if(prior)for(unsigned k=0;k<prior->nt;k++)if(old->t[k].used&&!credited[k]&&sameSource(prior,k,f,z)){
                TxWindow have=old->t[k].resident;
                if((!have.w&&sub==base)||cropPass(p,z,t,have))s->resident=have;
                if(windowEqual(s->resident,have)){credited[k]=true;matches++;reuse+=old->t[k].bytes;break;}
            }
            s->bytes=s->resident.w?pages(s->resident.w*s->resident.h):base;warm+=s->bytes;
        }
        pressure=whole;for(unsigned k=0;k<6;k++){
            unsigned best=0,id=0;
            for(unsigned z=0;z<f->nt;z++)if(savings[z]>best){best=savings[z];id=z;}
            if(!best)break;
            pressure-=best;savings[id]=0;
        }
        if(prior)for(unsigned z=0;z<prior->nt;z++)if(old->t[z].used)prev+=old->t[z].bytes;
        both=prev+warm-reuse;
        printf("%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
            f->frame,p->n,p->palUpper,p->fail,p->nonbinary,whole,minimum,pressure,warm,both,reuse,warm-reuse,chosen,matches);
    }
    return 0;
}
