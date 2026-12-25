#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Symbolset symbolset;
extern Tacset tacset;

typedef struct Bucket{
    int **bucket;
    int *pernum;
}Bucket;

typedef struct Ancestor{
    int *ancestor;
    int *minsemi;
}Ancestor;

void initdfn(int *visited,int *dfnset,int *parent,int *varid,CFG *cfg,int block,int *index){
    visited[block]=1;
    dfnset[block]=(*index)++;
    varid[(*index)-1]=block;//记录生成树位置对应的block
    for(int i=0;i<cfg->bblock[block].backnum;i++){
        int backblockid=cfg->bblock[block].back[i];
        if(visited[backblockid]==0){
            parent[backblockid]=block;
            initdfn(visited,dfnset,parent,varid,cfg,backblockid,index);
        }
    }
}

void funion(Ancestor vancestor,int parent,int child){
    vancestor.ancestor[child]=parent;
}

void compress(Ancestor vancestor,int temp,int *semi,int *dfnset){
    if(vancestor.ancestor[temp]!=temp){
        compress(vancestor,vancestor.ancestor[temp],semi,dfnset);
        if(dfnset[semi[vancestor.minsemi[vancestor.ancestor[temp]]]]<dfnset[semi[vancestor.minsemi[temp]]]){
            vancestor.minsemi[temp]=vancestor.minsemi[vancestor.ancestor[temp]];
        }//如果temp的ancestor不是真正的祖先，就说明它实际上不可能是semi，就要继续往上走，顺便更新特码的ancestor的minsemi
        vancestor.ancestor[temp]=vancestor.ancestor[vancestor.ancestor[temp]];
    }
}

int findsemi(Ancestor vancestor,int temp,int *semi,int *dfnset){
    if(vancestor.ancestor[temp]==temp)return vancestor.minsemi[temp];
    else{
        compress(vancestor,temp,semi,dfnset);
        int root=vancestor.ancestor[temp];
        if(dfnset[semi[vancestor.minsemi[root]]]<dfnset[semi[vancestor.minsemi[temp]]]){
            vancestor.minsemi[temp]=vancestor.minsemi[vancestor.ancestor[temp]];
        }
        return vancestor.minsemi[temp];//返回当前路径(dfn大于temp的路径)上的具有最小semi的结点
    }
}

int* lengauer_tarjan(CFG *cfg){//计算算法需要一个明确的入口
    int size=cfg->blocknum;
    int *idom=(int*)calloc(size,sizeof(int));
    int *dfnset=(int*)calloc(size,sizeof(int));
    int *semi=(int*)calloc(size,sizeof(int));
    int *parent=(int*)calloc(size,sizeof(int));
    int *varid=(int*)calloc(size,sizeof(int));
    Bucket buck;
    Ancestor vancestor;
    vancestor.ancestor=(int*)calloc(size,sizeof(int));
    vancestor.minsemi=(int*)calloc(size,sizeof(int));
    buck.bucket=(int**)malloc(sizeof(int*)*size);
    buck.pernum=(int*)calloc(size,sizeof(int));
    for(int i=0;i<size;i++){
        semi[i]=i;
        vancestor.minsemi[i]=i;//初始时，minsemi指向自身，有利于回溯时的第一次更新
        vancestor.ancestor[i]=i;
        buck.bucket[i]=(int*)malloc(sizeof(int)*size);
    }
    int *visited=(int*)calloc(size,sizeof(int));
    int index=0;
    initdfn(visited,dfnset,parent,varid,cfg,0,&index);
    free(visited);
    for(int i=cfg->blocknum-1;i>0;i--){//逆向处理时，如果它只有一个前驱，就说明它的semi就是前驱，因为如果有另一条路径，它一定有dfn大的前驱
        int curblock=varid[i];
        for(int j=0;j<cfg->bblock[curblock].frontnum;j++){//有意思的是，当出现了dfn大于cur的前驱时，大于的那条路径的semi已经被计算了
            int frontblock=cfg->bblock[curblock].front[j];
            int tempcand;
            if(dfnset[frontblock]<dfnset[curblock])tempcand=frontblock;
            else{
                int frontsemi=findsemi(vancestor,frontblock,semi,dfnset);
                tempcand=semi[frontsemi];//半必经结点定理要求dfn大的情况下，返回的最小semi是dfn所有都大的那条路径的最小semi
            }
            if(dfnset[tempcand]<dfnset[semi[curblock]])semi[curblock]=tempcand;
        }//由于是逆向处理的，所以它记录的只会是离cur最近的真正的semi
        buck.bucket[semi[curblock]][buck.pernum[semi[curblock]]++]=curblock;
        funion(vancestor,parent[curblock],curblock);

        for(int j=0;j<buck.pernum[parent[curblock]];j++){//此时所有大于parent[curblock]的结点都已被分析
            int tempnode=buck.bucket[parent[curblock]][j];
            int tempidom=findsemi(vancestor,tempnode,semi,dfnset);//它们到parent[curblock]路径上的最小semi
            if(semi[tempidom]==semi[tempnode])idom[tempnode]=semi[tempnode];
            else idom[tempnode]=tempidom;
        }
        buck.pernum[parent[curblock]]=0;
    }

    for(int i=1;i<cfg->blocknum;i++){
        int temp=varid[i];
        if(idom[temp]!=semi[temp])idom[temp]=idom[idom[temp]];//此前idom被赋予的都是semi，所以此时用的是idom嵌套
        else continue;
    }
    free(dfnset);
    free(semi);
    free(parent);
    free(varid);
    free(vancestor.ancestor);
    free(vancestor.minsemi);
    for(int i=0;i<cfg->blocknum;i++)free(buck.bucket[i]);
    free(buck.bucket);
    free(buck.pernum);
    return idom;
}