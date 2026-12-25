#include "Basic_datastructure.h"

extern Roughbb roughbb;

int reach_bfs(CFG *cfg){
    int reachnum=0;
    int start=cfg->labelid[cfg->funclabel];
    int *queue=(int*)malloc(sizeof(int)*(cfg->blocknum));
    int first=0,last=0;
    queue[last++]=start;
    cfg->ifreach[start]=1;
    reachnum++;
    while(first<last){
        int temp=queue[first++];
        for(int i=0;i<cfg->bblock[temp].backnum;i++){
            int backblock=cfg->bblock[temp].back[i];
            if(!(cfg->ifreach[backblock])){
                queue[last++]=backblock;
                cfg->ifreach[backblock]=1;
                reachnum++;
            }
        }
    }
    free(queue);
    return reachnum;
}

void delete_notreach(int newblocknum,CFG *cfg){
    Bblock *newbblock=(Bblock*)malloc(sizeof(Bblock)*newblocknum);
    for(int i=0;i<newblocknum;i++){
        newbblock[i].backnum=0;
        newbblock[i].frontnum=0;
        newbblock[i].front=NULL;
        newbblock[i].back=NULL;
        newbblock[i].phiset.phinum=0;
        newbblock[i].phiset.phicode=NULL;
    }
    int idx=0;
    int *record=(int*)calloc(cfg->blocknum,sizeof(int));
    for(int i=0;i<cfg->blocknum;i++){
        if(!(cfg->ifreach[i]))continue;
        record[i]=idx++;
    }
    idx=0;
    for(int i=0;i<cfg->blocknum;i++){
        if(!(cfg->ifreach[i]))continue;
        newbblock[idx].blocklabel=cfg->bblock[i].blocklabel;
        newbblock[idx].startcode=cfg->bblock[i].startcode;
        newbblock[idx].endcode=cfg->bblock[i].endcode;
        newbblock[idx].backnum=cfg->bblock[i].backnum;
        newbblock[idx].back=(int*)malloc(sizeof(int)*(newbblock[idx].backnum));
        for(int j=0;j<newbblock[idx].backnum;j++)newbblock[idx].back[j]=record[cfg->bblock[i].back[j]];
        int curlabel=cfg->bblock[i].blocklabel;
        cfg->labelid[curlabel]=idx;//更新标签
        for(int j=0;j<cfg->bblock[i].frontnum;j++){
            int curblock=cfg->bblock[i].front[j];
            if(!(cfg->ifreach[curblock]))continue;
            newbblock[idx].frontnum++;
            newbblock[idx].front=realloc(newbblock[idx].front,sizeof(int)*(newbblock[idx].frontnum));
            newbblock[idx].front[newbblock[idx].frontnum-1]=record[curblock];
        }
        idx++;
    }
    for (int i=0;i<cfg->blocknum;i++) {
        free(cfg->bblock[i].front);
        free(cfg->bblock[i].back);
    }
    free(cfg->bblock);
    free(record);
    cfg->blocknum=idx;
    cfg->bblock=newbblock;
}

void reach_analysis(){
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *temp=roughbb.funcsymbolset[i]->infor.func.funcfg;
        temp->ifreach=(int*)calloc(temp->blocknum,sizeof(int));
        int reachnum=reach_bfs(temp);
        if(reachnum<temp->blocknum)delete_notreach(reachnum,temp);
        free(temp->ifreach);
    }
}