/* Optional generic visible tile rectangle. Exactly the same ETC1 block
 * decoder and PICA tile ordering; no transcoding and no pixel changes. */
bool tmnxDecodeETCRegion(const C3D_Tex*t,unsigned x0,unsigned y0,unsigned w,unsigned h,uint32_t*out){
    if(!t||!t->data||!out||t->fmt!=GPU_ETC1||!w||!h||
       ((x0|y0|w|h|t->width|t->height)&7u)||
       x0>t->width||y0>t->height||w>t->width-x0||h>t->height-y0)
        return false;
    if(t->size<(unsigned)t->width*t->height/2u)return false;
    const uint8_t*data=t->data;
    const unsigned tilePitch=(unsigned)t->width/8u;
    for(unsigned y=0;y<h;y+=8){
        const uint8_t *p=data+(((y+y0)/8u)*tilePitch+x0/8u)*32u;
        for(unsigned x=0;x<w;x+=8){
            decodeBlock(p,NULL,out+y*w+x,w);
            decodeBlock(p+8,NULL,out+y*w+x+4,w);
            decodeBlock(p+16,NULL,out+(y+4)*w+x,w);
            decodeBlock(p+24,NULL,out+(y+4)*w+x+4,w);
            p+=32;
        }
    }
    return true;
}
