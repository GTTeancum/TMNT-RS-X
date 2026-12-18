#include "opening_terrain.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static unsigned checks;
#define CHECK(x) do { ++checks; if (!(x)) { fprintf(stderr,"terrain check failed at line %d\n",__LINE__); return 1; } } while (0)

static void sidecar(uint8_t *out, unsigned cols, unsigned version)
{
    const uint8_t head[]={ 'M','V','Q',(uint8_t)version,0x40,0x01,0xd0,0x02,
        (uint8_t)cols,0,12,0,8,0,0,0 };
    memcpy(out,head,sizeof head);
    memset(out+sizeof head,2,cols);
    memset(out+sizeof head+cols,1,cols*(OPENING_TERRAIN_ROWS-1));
}

int main(void)
{
    uint8_t old[OPENING_TERRAIN_FILE_SIZE], full[OPENING_TERRAIN_FULL_FILE_SIZE+1];
    uint8_t wide[OPENING_TERRAIN_KO_FILE_SIZE+1];
    uint8_t route[OPENING_TERRAIN_ROUTE_FILE_SIZE+1];
    OpeningTerrain small,big,ko,path,tmp;
    const OpeningBody bug={-16,-8,32,16}, point={0,0,1,1};
    const OpeningCameraRect camera={320,535,800,805,true,true,true};
    const OpeningCameraRect passive={320,535,800,805,false,true,true};
    const OpeningVec3 from={780,792,0}, through={830,792,0};
    OpeningVec3 w;
    float floor;
    sidecar(old,OPENING_TERRAIN_COLS,'1');
    sidecar(full,OPENING_TERRAIN_FULL_COLS,'2');
    sidecar(wide,OPENING_TERRAIN_KO_COLS,'3');
    sidecar(route,OPENING_TERRAIN_ROUTE_COLS,'4');

    CHECK(opening_terrain_decode(&small,old,sizeof old));
    CHECK(small.cols==61 && small.cells==old+16);
    CHECK(opening_terrain_decode(&big,full,sizeof full-1));
    CHECK(big.cols==66 && big.cells==full+16);
    floor=-9;
    CHECK(opening_terrain_floor(&small,bug,624,744,&floor)==OPENING_GROUND_OK && floor==0);
    CHECK(opening_terrain_floor(&small,bug,416,744,&floor)==OPENING_GROUND_OK && floor==0);
    floor=-9;
    CHECK(opening_terrain_floor(&small,bug,800,744,&floor)==OPENING_GROUND_OUTSIDE && floor==-9);
    CHECK(opening_terrain_floor(&small,bug,816,792,&floor)==OPENING_GROUND_OUTSIDE && floor==-9);
    CHECK(opening_terrain_floor(&big,bug,800,744,&floor)==OPENING_GROUND_OK && floor==0);
    CHECK(opening_terrain_floor(&big,bug,816,792,&floor)==OPENING_GROUND_OK && floor==0);
    CHECK(opening_terrain_floor(&big,bug,832,807,&floor)==OPENING_GROUND_OK);
    floor=-9;
    CHECK(opening_terrain_floor(&big,bug,833,792,&floor)==OPENING_GROUND_OUTSIDE && floor==-9);
    CHECK(opening_terrain_floor(&big,point,847,815,&floor)==OPENING_GROUND_OK && floor==0);
    CHECK(opening_terrain_floor(&big,point,848,815,NULL)==OPENING_GROUND_OUTSIDE);
    CHECK(opening_terrain_floor(&big,point,847,816,NULL)==OPENING_GROUND_OUTSIDE);
    floor=-9;
    CHECK(opening_terrain_floor(&big,point,844,727,&floor)==OPENING_GROUND_SOLID && floor==-9);
    CHECK(opening_terrain_floor(&big,point,844,728,&floor)==OPENING_GROUND_OK && floor==0);
    CHECK(opening_terrain_floor(&big,bug,816,734,NULL)==OPENING_GROUND_SOLID);
    CHECK(opening_terrain_floor(&big,bug,336,736,NULL)==OPENING_GROUND_OK);
    CHECK(opening_terrain_floor(&big,bug,335,736,NULL)==OPENING_GROUND_OUTSIDE);

    CHECK(opening_terrain_step(&big,bug,&camera,true,from,through,&w)==OPENING_GROUND_OK && w.x==784);
    CHECK(opening_terrain_step(&big,bug,NULL,true,from,through,&w)==OPENING_GROUND_OK && w.x==830);
    CHECK(opening_terrain_step(&big,bug,&passive,true,from,through,&w)==OPENING_GROUND_OK && w.x==830);
    CHECK(opening_terrain_step(&small,bug,NULL,true,from,through,&w)==OPENING_GROUND_OUTSIDE && w.x==780);
    CHECK(opening_terrain_step(&big,bug,&camera,false,from,through,&w)==OPENING_GROUND_AIR && w.x==780);
    floor=-9;
    CHECK(opening_terrain_floor(&big,bug,NAN,792,&floor)==OPENING_GROUND_INVALID && floor==-9);
    CHECK(opening_terrain_floor(&big,(OpeningBody){0,0,0,1},816,792,NULL)==OPENING_GROUND_INVALID);
    CHECK(!opening_terrain_decode(NULL,old,sizeof old));

    tmp=big;
    CHECK(!opening_terrain_decode(&tmp,NULL,0) && !tmp.cells && !tmp.cols);
    tmp=big;
    CHECK(!opening_terrain_decode(&tmp,full,15) && !tmp.cells && !tmp.cols);
    CHECK(!opening_terrain_decode(&tmp,full,sizeof full-2));
    CHECK(!opening_terrain_decode(&tmp,full,sizeof full));
    CHECK(!opening_terrain_decode(&tmp,old,sizeof old-1));
    full[8]=61;
    CHECK(!opening_terrain_decode(&tmp,full,sizeof full-1));
    full[8]=66; full[3]='1';
    CHECK(!opening_terrain_decode(&tmp,full,sizeof full-1));
    full[3]='3';
    CHECK(!opening_terrain_decode(&tmp,full,sizeof full-1));
    full[3]='2'; full[14]=1;
    CHECK(!opening_terrain_decode(&tmp,full,sizeof full-1));
    full[14]=0; full[16+65]=1;
    CHECK(!opening_terrain_decode(&tmp,full,sizeof full-1));
    full[16+65]=2; full[16+66]=2;
    CHECK(!opening_terrain_decode(&tmp,full,sizeof full-1));
    full[16+66]=1; full[sizeof full-2]=0;
    CHECK(!opening_terrain_decode(&tmp,full,sizeof full-1));
    full[sizeof full-2]=1;
    CHECK(opening_terrain_decode(&tmp,full,sizeof full-1));

    CHECK(opening_terrain_decode(&ko,wide,sizeof wide-1));
    CHECK(ko.cols==80 && ko.cells==wide+16 && OPENING_TERRAIN_KO_FILE_SIZE==976);
    floor=-9;
    CHECK(opening_terrain_floor(&big,bug,859.200f,752.640f,&floor)==OPENING_GROUND_OUTSIDE && floor==-9);
    CHECK(opening_terrain_floor(&ko,bug,859.200f,752.640f,&floor)==OPENING_GROUND_OK && floor==0);
    CHECK(opening_terrain_floor(&ko,bug,944,808,NULL)==OPENING_GROUND_OK);
    CHECK(opening_terrain_floor(&ko,bug,945,808,NULL)==OPENING_GROUND_OUTSIDE);
    CHECK(opening_terrain_floor(&ko,bug,944,809,NULL)==OPENING_GROUND_OUTSIDE);
    CHECK(opening_terrain_floor(&ko,point,959,815,NULL)==OPENING_GROUND_OK);
    CHECK(opening_terrain_floor(&ko,point,960,815,NULL)==OPENING_GROUND_OUTSIDE);
    CHECK(opening_terrain_floor(&ko,point,959,816,NULL)==OPENING_GROUND_OUTSIDE);
    CHECK(opening_terrain_floor(&ko,point,959,727,NULL)==OPENING_GROUND_SOLID);
    CHECK(!opening_terrain_decode(&tmp,wide,sizeof wide-2));
    CHECK(!opening_terrain_decode(&tmp,wide,sizeof wide));
    wide[3]='2';
    CHECK(!opening_terrain_decode(&tmp,wide,sizeof wide-1));
    wide[3]='3'; wide[16+79]=1;
    CHECK(!opening_terrain_decode(&tmp,wide,sizeof wide-1));
    wide[16+79]=2; wide[sizeof wide-2]=0;
    CHECK(!opening_terrain_decode(&tmp,wide,sizeof wide-1));
    wide[sizeof wide-2]=1;
    CHECK(opening_terrain_decode(&tmp,wide,sizeof wide-1));

    /* The original reader supported resident holes/roof in legacy data. */
    old[16+61]=0;
    CHECK(opening_terrain_decode(&tmp,old,sizeof old));
    CHECK(opening_terrain_floor(&tmp,point,320,728,NULL)==OPENING_GROUND_NO_FLOOR);
    old[16+61]=3;
    CHECK(opening_terrain_decode(&tmp,old,sizeof old));
    CHECK(opening_terrain_floor(&tmp,point,320,728,NULL)==OPENING_GROUND_SOLID);
    old[16+61]=4;
    CHECK(!opening_terrain_decode(&tmp,old,sizeof old));
    CHECK(opening_terrain_decode(&path,route,sizeof route-1));
    CHECK(path.cols==110 && OPENING_TERRAIN_MAX_FILE_SIZE==1336);
    CHECK(opening_terrain_floor(&ko,bug,1110,784,NULL)==OPENING_GROUND_OUTSIDE);
    CHECK(opening_terrain_floor(&path,bug,1110,784,NULL)==OPENING_GROUND_OK);
    CHECK(opening_terrain_floor(&path,bug,1184,808,NULL)==OPENING_GROUND_OK);
    CHECK(opening_terrain_floor(&path,bug,1185,808,NULL)==OPENING_GROUND_OUTSIDE);
    CHECK(opening_terrain_floor(&path,bug,1184,809,NULL)==OPENING_GROUND_OUTSIDE);
    CHECK(opening_terrain_floor(&path,point,1199,727,NULL)==OPENING_GROUND_SOLID);
    CHECK(opening_terrain_floor(&path,point,1199,728,NULL)==OPENING_GROUND_OK);
    CHECK(!opening_terrain_decode(&tmp,route,sizeof route));
    CHECK(!opening_terrain_decode(&tmp,route,sizeof route-2));
    route[16+109]=1;
    CHECK(!opening_terrain_decode(&tmp,route,sizeof route-1));
    route[16+109]=2;
    route[sizeof route-2]=0;
    CHECK(!opening_terrain_decode(&tmp,route,sizeof route-1));
    route[sizeof route-2]=1;
    route[3]='3';
    CHECK(!opening_terrain_decode(&tmp,route,sizeof route-1));
    route[3]='4';
    CHECK(opening_terrain_decode(&tmp,route,sizeof route-1));
    printf("PASS: %u legacy/full terrain decoder, sweep, camera and support checks.\n",checks);
    return 0;
}
