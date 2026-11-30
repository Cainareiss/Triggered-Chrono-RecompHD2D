/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "movie.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

static int samples_count;
static void audio(const float *s,int n,int rate,void *u)
{
    (void)u; assert(rate==44100 && n>0);
    for(int i=0;i<n*2;i++) assert(isfinite(s[i]));
    samples_count+=n;
}
int main(int argc,char **argv)
{
    assert(argc==2);
    char p[4096],err[256];
    snprintf(p,sizeof p,"%s/valid.mpg",argv[1]);
    ct_movie *m=movie_open(p,audio,NULL,err,sizeof err);
    if(!m) fprintf(stderr,"%s\n",err);
    assert(m && movie_width(m)==320 && movie_height(m)==240);
    int live=1,ticks=0;
    while(live && ticks++<300) live=movie_step(m,1.0/60.0);
    assert(!live && movie_frames(m)>=30 && movie_frames(m)<=36);
    assert(samples_count>40000);
    const uint8_t *rgba=movie_pixels(m);
    for(int i=0;i<320*240;i++) assert(rgba[i*4+3]==255);
    assert(rgba[0]>180 && rgba[1]<50 && rgba[2]<50);
    movie_close(m);
    const char *bad[]={"missing.mpg","fake.mpg","mpeg2.mpg","large.mpg","truncated.mpg"};
    for(int i=0;i<5;i++) {
        snprintf(p,sizeof p,"%s/%s",argv[1],bad[i]);
        m=movie_open(p,NULL,NULL,err,sizeof err);
        assert(!m && err[0]);
    }
    snprintf(p,sizeof p,"%s/silent.mpg",argv[1]);
    m=movie_open(p,NULL,NULL,err,sizeof err);assert(m);
    for(int i=0;i<120 && movie_step(m,1.0/60.0);i++) {}
    assert(movie_frames(m)>20);movie_close(m);
    const char *roots[]={"/nonexistent",argv[1]};
    assert(movie_find(roots,2,"teste.mpg",p,sizeof p));
    assert(!movie_find(roots,2,"../valid.mpg",p,sizeof p));
    assert(!movie_find(roots,2,"abertura.mpg",p,sizeof p) && !p[0]);
    char tiny[3];assert(!movie_find(roots,2,"teste.mpg",tiny,sizeof tiny));
    char fallback[4096], expected[4096];
    snprintf(fallback, sizeof fallback, "%s/second", argv[1]);
    const char *installations[] = {NULL, "", argv[1], fallback};
    const char *filenames[] = {"abertura.mpg", "m1_ds.mpg", "m2_ds.mpg",
        "m3_ds.mpg", "m4_ds.mpg", "m5_ds.mpg", "m6_ds.mpg", "m7_ds.mpg",
        "enosp1_ds.mpg", "enosp2_ds.mpg"};
    assert(sizeof filenames / sizeof filenames[0] == MOVIE_CATALOG_COUNT);
    for (int i = 0; i < MOVIE_CATALOG_COUNT; i++) {
        assert(!strcmp(movie_catalog[i].filename, filenames[i]) && movie_catalog[i].title[0]);
        assert(movie_find(installations, 4, filenames[i], p, sizeof p));
        snprintf(expected, sizeof expected, "%s/%sCUTSCENES/%s",
                 argv[1], i == 1 ? "" : "second/", filenames[i]);
        assert(!strcmp(p, expected));
    }
    assert(!movie_find(installations, 4, "unknown.mpg", p, sizeof p) && !p[0]);
    assert(!movie_find(installations, 4, NULL, p, sizeof p) && !p[0]);
    assert(!movie_find(NULL, 1, "m1_ds.mpg", p, sizeof p) && !p[0]);
    int x,y,w,h;movie_fit(1920,1080,4.0/3,&x,&y,&w,&h);
    assert(x==240 && y==0 && w==1440 && h==1080);
    movie_fit(800,600,16.0/9,&x,&y,&w,&h);
    assert(x==0 && y==75 && w==800 && h==450);
    puts("Movie decode, MP2, alpha, unsupported files, discovery and aspect: passed");
}
