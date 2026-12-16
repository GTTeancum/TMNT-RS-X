/* SPDX-License-Identifier: GPL-3.0-or-later */
static int shadowMain(int argc,char**argv){
    if(argc!=3)return 2;
    MNative*f=mFrames;if(!loadNative(f,argv[2]))return 3;
    memcpy(replayTex,f->tex,sizeof replayTex);memcpy(replayCompact,f->packed,sizeof replayCompact);unpackedCount=f->nt;
    target=targetNew(400,240,400,240);if(!target)return 3;
    shadowBase=target->frameBuf.colorBuf; ttmClip.fault=false;ttmClip.enabled=false;
    shadowActive=true; C2D_TargetClear(target,f->seed.rgba);
    const MRect full={0,0,400,240};
    for(unsigned k=0;k<f->n;k++){
        unsigned d,e;
        shadowDrawPixels=0;
        if(!mRender(f,k,full,NULL,NULL,&d,&e))return 6;
        shadowDraws+=(shadowDrawPixels>0);
    }
    shadowActive=false;
    bool depthEqual=!memcmp(target->depth,f->expected->q,400*240*4u);
    if(!depthEqual)return 7;
    unsigned sum[4]={0},max[4]={0},diff[4]={0},changedRGB=0,changedRGBA=0,changedRGB2=0,
             coverage=0,stack=0,stack_changed_rgb=0,maxStack=0;
    unsigned tiles[25*15]={0},tileCount=0,tileMax=0,components=0,largest=0;
    for(unsigned i=0;i<400u*240u;i++){
        uint32_t p=rd32(f->expected->p+4*i),q=shadowBase[i];bool rgb=false,rgb2=false;
        if(shadowPixels[i])coverage++;
        if(shadowPixels[i]>1)stack++;
        if(shadowPixels[i]>maxStack)maxStack=shadowPixels[i];
        for(unsigned c=0;c<4;c++){
            unsigned x=ch(p,c),y=ch(q,c),v=x>y?x-y:y-x;
            sum[c]+=v;diff[c]+=v!=0;if(v>max[c])max[c]=v;
            rgb|=c<3&&v;rgb2|=c<3&&v>1;
        }
        if(rgb){
            changedRGB++;stack_changed_rgb+=shadowPixels[i]>1;
            unsigned j=((i/400)/16)*25+(i%400)/16;
            if(++tiles[j]>tileMax)tileMax=tiles[j];
        }
        changedRGB2+=rgb2;
        changedRGBA+=p!=q;
    }
    unsigned todo[25*15];bool seen[25*15]={0};
    for(unsigned i=0;i<25u*15u;i++)if(tiles[i]){
        tileCount++;if(seen[i])continue;
        unsigned a=0,b=0,voxels=0;todo[b++]=i;seen[i]=true;components++;
        while(a<b){
            unsigned u=todo[a++];voxels+=tiles[u];
            const unsigned neigh[4]={u%25?u-1:375,u%25!=24?u+1:375,u>=25?u-25:375,u<350?u+25:375};
            for(unsigned j=0;j<4;j++){
                unsigned t=neigh[j];if(t>=375||seen[t]||!tiles[t])continue;
                seen[t]=true;todo[b++]=t;
            }
        }
        if(voxels>largest)largest=voxels;
    }
    unsigned fragments=0,uncal=0;
    for(unsigned a=1;a<255;a++){
        fragments+=shadowAlpha[a];
        if(a!=1&&a!=127&&a!=128&&a!=143&&a!=199&&a!=246&&a!=254)uncal+=shadowAlpha[a];
    }
    printf("{\"frame\":%u,\"draws\":%u,\"fractional_draws\":%u,\"fragments\":%u,\"alpha_outside_ramps\":%u,\"covered_pixels\":%u,\"stacked_pixels\":%u,\"max_stack\":%u,\"changed_stack_rgb\":%u,\"rgb_changed\":%u,\"rgba_changed\":%u,\"rgb_gt1\":%u,\"tile_count\":%u,\"peak_tile_changed\":%u,\"tile_components\":%u,\"largest_cluster_pixels\":%u,\"absolute_sum_rgba\":[",
           f->frame,f->n,shadowDraws,fragments,uncal,coverage,stack,maxStack,stack_changed_rgb,changedRGB,changedRGBA,changedRGB2,tileCount,tileMax,components,largest);
    for(unsigned c=0;c<4;c++)printf("%s%u",c?",":"",sum[c]);
    printf("],\"max_rgba\":[");
    for(unsigned c=0;c<4;c++)printf("%s%u",c?",":"",max[c]);
    printf("],\"changed_rgba\":[");
    for(unsigned c=0;c<4;c++)printf("%s%u",c?",":"",diff[c]);
    printf("],\"stage_rounding_errors\":[");
    for(unsigned c=0;c<4;c++)printf("%s%u",c?",":"",shadowOneRoundError[c]);
    printf("],\"depth_exact\":true,\"alpha_histogram\":{");
    bool started=false;
    for(unsigned i=0;i<256;i++)if(shadowAlpha[i]){printf("%s\"%u\":%u",started?",":"",i,shadowAlpha[i]);started=true;}
    printf("},");
    /* Cheap visible-command preflight mirrors the named WDraw predicates.
       It is not the live driver's UV fit, conversion, queue or residency. */
    unsigned visible=0,rotate=0,badShape=0,cmp=0,badBlend=0,a8state=0,noPal=0,binSize=0;
    unsigned fmt[sizeof bppForFmt]={0};bool used[RC_TEXTURES]={0};
    for(unsigned i=0;i<f->n;i++){
        ReplayOp *o=f->op+i;RcDraw d;RcState st;memcpy(&d,o->p,sizeof d);memcpy(&st,o->q,sizeof st);
        if(d.w<=0||d.h<=0||!(st.z_mask&(GPU_WRITE_COLOR|GPU_WRITE_DEPTH)))continue;
        Draw g={.left=d.left,.top=d.top,.w=d.w,.h=d.h,.angle=d.angle,.cx=d.cx,.cy=d.cy};
        float x,y,h,v;bounds(&g,d.angle?cosf(d.angle):1,d.angle?sinf(d.angle):0,&x,&y,&h,&v);
        if(clipFrom(x,400)>=clipFrom(h,400)||clipFrom(y,240)>=clipFrom(v,240))continue;
        ++visible;bool col=(st.z_mask&GPU_WRITE_COLOR)!=0;
        rotate+=d.angle||!allSolid(&d.tint);
        cmp+=(st.depth&&st.z_func!=GPU_ALWAYS&&st.z_func!=GPU_GEQUAL&&st.z_func!=GPU_GREATER)||
             (st.alpha&&((st.a_func!=GPU_ALWAYS&&st.a_func!=GPU_GEQUAL&&st.a_func!=GPU_GREATER)||st.a_ref<0||st.a_ref>255));
        badBlend+=col&&!(st.dst_rgb==GPU_ONE_MINUS_SRC_ALPHA&&st.dst_a==GPU_ONE_MINUS_SRC_ALPHA&&
                       ((st.src_rgb==GPU_SRC_ALPHA&&st.src_a==GPU_SRC_ALPHA)||(st.src_rgb==GPU_ONE&&st.src_a==GPU_ONE)));
        if(d.texture==UINT32_MAX)continue;
        C3D_Tex *t=f->tex+d.texture;unsigned ffmt=(unsigned)t->fmt;
        fmt[ffmt]++;
        if(!used[d.texture]){
            used[d.texture]=true; binSize+=((unsigned)t->width*t->height+4095u)&~4095u;
        }
        badShape+=(o->flags!=GPU_NEAREST)||(ffmt!=GPU_L4&&ffmt!=GPU_L8&&ffmt!=GPU_A8&&ffmt!=GPU_RGBA4&&ffmt!=GPU_RGBA5551);
        noPal+=(ffmt==GPU_L4||ffmt==GPU_L8)&&!o->value;
        a8state+=ffmt==GPU_A8&&(col||d.tint.corners[0].color>>24!=255||d.tint.corners[0].blend!=0||
                    st.env[4].rgbFunc||st.env[5].rgbFunc||st.env[4].alphaFunc||st.env[5].alphaFunc);
    }
    printf("\"static_visible_draws\":%u,\"static_rotation_or_gradient\":%u,\"static_bad_texture_or_filter\":%u,\"static_bad_cmp\":%u,\"static_other_blend\":%u,\"static_bad_a8_state\":%u,\"static_indexed_missing_palette\":%u,\"whole_promoted_page_bytes_upper\":%u,\"visible_texture_formats\":[",
           visible,rotate,badShape,cmp,badBlend,a8state,noPal,binSize);
    for(unsigned k=0;k<14;k++)printf("%s%u",k?",":"",fmt[k]);
    printf("]}\n");
    return 0;
}
