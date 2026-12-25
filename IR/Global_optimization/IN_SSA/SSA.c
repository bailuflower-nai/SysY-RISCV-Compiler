#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Symbolset symbolset;
extern Tacset tacset;

typedef struct Bucket{
    int **bucket;
    int *pernum;
}Bucket;

int **all_version_statistics;
Bucket **alldomtree;

extern void semi_pruned_SSA(CFG *cfg,int vregsize,int localidx,Marginal marginal);
extern void Re_call(CFG *cfg,int localidx,int vregsize,int *idom,int **all_version_statistics,int functionid);
extern int *lengauer_tarjan(CFG *cfg);

Marginal marginal_analysis(CFG *cfg,int *idom){//支配边界，计算的是phi的汇点一些自然落入的block，汇点自然是后继
    Marginal temp;
    temp.mset=(int**)malloc(sizeof(int*)*(cfg->blocknum));
    temp.msize=(int*)calloc(cfg->blocknum,sizeof(int));
    for(int i=0;i<cfg->blocknum;i++){
        temp.mset[i]=(int*)calloc(cfg->blocknum,sizeof(int));
    }
    for(int i=1;i<cfg->blocknum;i++){
        Bblock curblock=cfg->bblock[i];
        if(curblock.frontnum>1){
            for(int j=0;j<curblock.frontnum;j++){
                int frontblcokid=curblock.front[j];
                while(frontblcokid!=idom[i]){
                    temp.mset[frontblcokid][temp.msize[frontblcokid]++]=i;
                    frontblcokid=idom[frontblcokid];
                }
            }
        }
    }
    return temp;
}

void SSA(){
    alldomtree=(Bucket**)malloc(sizeof(Bucket*)*(roughbb.funcnum));
    all_version_statistics=(int**)malloc(sizeof(int*)*(roughbb.funcnum));
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *curcfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
        int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;
        int *idom=lengauer_tarjan(curcfg);
        Marginal marginal=marginal_analysis(curcfg,idom);
        semi_pruned_SSA(curcfg,vregsize,localidx,marginal);
        Re_call(curcfg,localidx,vregsize,idom,all_version_statistics,i);
        for(int j=0;j<curcfg->blocknum;j++){
            free(marginal.mset[j]);
        }
        free(marginal.mset);
        free(marginal.msize);
        free(idom);
    }
}