#include "IR/Local_optimization/active_analysis.h"

extern Roughbb roughbb;//此时phi集都存在block里
extern Symbolset symbolset;
extern Tacset tacset;

int *versionset;

typedef struct Bucket{
    int **bucket;
    int *pernum;
}Bucket;

extern Bucket **alldomtree;

typedef struct phistack{
    int **phiver;
    int *vernum;
    int capacity;
}phistack;

extern IRoperand **all_typeset;
IRoperand *typeset;
bool *recall_ifsign;

int iflocalvar(IRoperand opd){
    if(opd.optype==OPvar){
        if(symbolset.sets[opd.data.symbolads].infor.var.isparam && symbolset.sets[opd.data.symbolads].type.ndim)return 0;
        if(symbolset.sets[opd.data.symbolads].type.ndim)return 0;//数组也不要
        if(symbolset.sets[opd.data.symbolads].infor.var.ifglobal==false){
            return 1;
        }
    }
    return 0;
}
//regssa必须在变量重命名之前，因为变量重命名对于局部变量的store采取使用处理，但是这对于局部变量的语义是不正确的(reg)，必须在之前将局部变量提升为reg
void mem2reg(CFG *cfg,int vregsize,int cfgid){//把局部变量提升到寄存器层面来做
    for(int i=0;i<cfg->blocknum;i++){
        Phiset *tempphiset=&(cfg->bblock[i].phiset);
        for(int j=0;j<tempphiset->phinum;j++){//寄存器phi
            phi *curphi=&(tempphiset->phicode[j]);
            if(iflocalvar(curphi->phiid)){
                curphi->phiid.optype=OPreg;
                curphi->phiid.regtype=(symbolset.sets[curphi->phiid.data.symbolads].type.base==Sint)?regint:regfloat;
                curphi->phiid.regid=symbolset.sets[curphi->phiid.data.symbolads].infor.var.localid+vregsize;
                for(int k=0;k<cfg->bblock[i].frontnum;k++){
                    curphi->argset[k].optype=OPreg;
                    curphi->argset[k].regid=curphi->phiid.regid;
                }
            }
        }

        for(int j=cfg->bblock[i].startcode;j<=cfg->bblock[i].endcode;j++){
            Tac *curtac=&(tacset.taccode[j]);
            if(curtac->irop==IRstore){
                if(iflocalvar(curtac->opd1)){
                    curtac->irop=IRmov;
                    IRoperand temp=curtac->rst;
                    curtac->rst.optype=OPreg;
                    curtac->rst.regtype=(symbolset.sets[curtac->opd1.data.symbolads].type.base==Sint)?regint:regfloat;
                    curtac->rst.regid=symbolset.sets[curtac->opd1.data.symbolads].infor.var.localid+vregsize;
                    if(!recall_ifsign[symbolset.sets[curtac->opd1.data.symbolads].infor.var.localid]){
                        all_typeset[cfgid][curtac->rst.regid]=curtac->rst;
                        recall_ifsign[symbolset.sets[curtac->opd1.data.symbolads].infor.var.localid]=true;
                    }
                    curtac->rst.version=curtac->opd1.version;
                    curtac->opd1=temp;
                }
            }
            if(curtac->irop==IRload){
                if(iflocalvar(curtac->opd1)){
                    curtac->irop=IRmov;
                    curtac->opd1.optype=OPreg;
                    curtac->opd1.regtype=(symbolset.sets[curtac->opd1.data.symbolads].type.base==Sint)?regint:regfloat;
                    curtac->opd1.regid=symbolset.sets[curtac->opd1.data.symbolads].infor.var.localid+vregsize;
                    if(!recall_ifsign[symbolset.sets[curtac->opd1.data.symbolads].infor.var.localid]){
                        all_typeset[cfgid][curtac->opd1.regid]=curtac->opd1;
                        recall_ifsign[symbolset.sets[curtac->opd1.data.symbolads].infor.var.localid]=true;
                    }
                }
            }
        }

    }
}

Bucket* init_domtree(int size){
    Bucket *temp=(Bucket*)malloc(sizeof(Bucket));
    temp->bucket=(int**)malloc(sizeof(int*)*size);
    temp->pernum=(int*)calloc(size,sizeof(int));
    for(int i=0;i<size;i++)temp->bucket[i]=(int*)malloc(sizeof(int)*size);
    return temp;
}

phistack* init_phistack(int volume){
    phistack *temp=(phistack*)malloc(sizeof(phistack));
    temp->capacity=10;
    temp->vernum=(int*)calloc(volume,sizeof(int));
    temp->phiver=(int**)malloc(sizeof(int*)*volume);
    for(int i=0;i<volume;i++)temp->phiver[i]=(int*)calloc(temp->capacity,sizeof(int));
    return temp;
}

void push_phi(phistack *temp,int varid){
    if(temp->vernum[varid]>=temp->capacity){
        temp->phiver[varid]=realloc(temp->phiver[varid],(temp->vernum[varid]+temp->capacity)*sizeof(int));
    }
    temp->phiver[varid][temp->vernum[varid]++]=versionset[varid]++;
}

int checkid(IRoperand temp,int vregsize){
    if(temp.optype==OPreg)return temp.regid;
    else if(temp.optype==OPvar)return symbolset.sets[temp.data.symbolads].infor.var.localid+vregsize;
}

void version_config(IRoperand *opd,phistack *temp,int vregsize){
    if(opd->optype==OPreg){
        opd->version=temp->phiver[opd->regid][temp->vernum[opd->regid]-1];
    }
    else if(opd->optype==OPvar){
        int varid=symbolset.sets[opd->data.symbolads].infor.var.localid+vregsize;
        opd->version=temp->phiver[varid][temp->vernum[varid]-1];
    }
}

void dfs_recall(CFG *cfg,phistack *tempphi,Bucket *domtree,int curblockid,int vregsize,int localidx){
    Bblock *curblock=&(cfg->bblock[curblockid]);
    //phi处理
    int *copystack=(int*)calloc(vregsize+localidx,sizeof(int));
    for(int i=0;i<vregsize+localidx;i++){
        copystack[i]=tempphi->vernum[i];
    }
    Phiset *curphiset=&(curblock->phiset);
    for(int i=0;i<curphiset->phinum;i++){
        IRoperand curop=curphiset->phicode[i].phiid;
        int curid=checkid(curop,vregsize);
        curphiset->phicode[i].phiid.version=versionset[curid];
        push_phi(tempphi,curid);
    }
    for(int i=curblock->startcode;i<=curblock->endcode;i++){//tac处理
        Tac *curtac=&(tacset.taccode[i]);
        switch(curtac->irop){
            int curid;
            case IRgoto:case IRlabel:break;
            case IRadd:case IRmul:case IRdiv:case IRsub:case IRmod:case IRequal:case IRnequal:
            case IRless:case IRmore:case IRlequal:case IRmequal:
            version_config(&(curtac->opd1),tempphi,vregsize);version_config(&(curtac->opd2),tempphi,vregsize);
            curid=checkid(curtac->rst,vregsize);
            curtac->rst.version=versionset[curid];
            push_phi(tempphi,curid);break;
            case IRcall:
            if(curtac->rst.optype==OPreg){
                curid=checkid(curtac->rst,vregsize);
                curtac->rst.version=versionset[curid];
                push_phi(tempphi,curid);
            }
            break;
            case IRreturn:case IRarg:
            if(curtac->opd1.optype==OPreg || curtac->opd1.optype==OPvar){
                version_config(&(curtac->opd1),tempphi,vregsize);
            }
            break;
            case IRbr:
            if(curtac->rst.optype==OPreg || curtac->rst.optype==OPvar){
                version_config(&(curtac->rst),tempphi,vregsize);
            }
            break;
            case IRmov:
            version_config(&(curtac->opd1),tempphi,vregsize);
            curid=checkid(curtac->rst,vregsize);
            curtac->rst.version=versionset[curid];
            push_phi(tempphi,curid);break;
            case IRparam:
            curid=checkid(curtac->rst,vregsize);
            curtac->rst.version=versionset[curid];
            push_phi(tempphi,curid);break;
            case IRads:
            if(iflocalvar_notargarray(curtac->opd1))version_config(&(curtac->opd1),tempphi,vregsize);
            else if(curtac->opd1.optype==OPreg)version_config(&(curtac->opd1),tempphi,vregsize);
            version_config(&(curtac->opd2),tempphi,vregsize);
            curid=checkid(curtac->rst,vregsize);
            curtac->rst.version=versionset[curid];
            push_phi(tempphi,curid);break;
            case IRload:
            if(iflocalvar_notargarray(curtac->opd1))version_config(&(curtac->opd1),tempphi,vregsize);
            else if(curtac->opd1.optype==OPreg)version_config(&(curtac->opd1),tempphi,vregsize);
            curid=checkid(curtac->rst,vregsize);
            curtac->rst.version=versionset[curid];
            push_phi(tempphi,curid);break;
            case IRstore:
            if(iflocalvar_notargarray(curtac->opd1)){
                curid=checkid(curtac->opd1,vregsize);
                curtac->opd1.version=versionset[curid];
//                push_phi(tempphi,curid);
                version_config(&(curtac->opd1),tempphi,vregsize);
            }
            else if(curtac->opd1.optype==OPreg){//数组部分，但是不应该被压入phistack
                curid=checkid(curtac->opd1,vregsize);
                curtac->opd1.version=versionset[curid];
                version_config(&(curtac->opd1),tempphi,vregsize);
//                push_phi(tempphi,curid);
            }
            version_config(&(curtac->rst),tempphi,vregsize);
        }
    }

    for(int i=0;i<curblock->backnum;i++){//后续参数填充,前面要做version初始-1，表示无
        Bblock *backblock=&(cfg->bblock[curblock->back[i]]);
        int relative;
        for(int j=0;j<backblock->frontnum;j++){
            if(backblock->front[j]==curblockid){
                relative=j;
                break;
            }
        }
        Phiset *backphiset=&(backblock->phiset);
        for(int j=0;j<backphiset->phinum;j++){
            if(backphiset->phicode[j].argset[relative].optype!=OPnull){
                int backphiid=checkid(backphiset->phicode[j].argset[relative],vregsize);
                backphiset->phicode[j].argset[relative].version=tempphi->phiver[backphiid][tempphi->vernum[backphiid]-1];
                backphiset->phicode[j].argset[relative].regtype=(typeset[backphiid].regtype==regint)?regint:(typeset[backphiid].regtype==regfloat)?regfloat:regvoid;
            }
        }
    }

    for(int i=0;i<domtree->pernum[curblockid];i++){//传播
        int backid=domtree->bucket[curblockid][i];
        dfs_recall(cfg,tempphi,domtree,backid,vregsize,localidx);
    }
    int *temp=tempphi->vernum;
    tempphi->vernum=copystack;
    free(temp);
}

void Re_call(CFG *cfg,int localidx,int vregsize,int *idom,int **all_version_statistics,int functionid){
    recall_ifsign=(bool*)calloc(localidx,sizeof(bool));
    mem2reg(cfg,vregsize,functionid);
    
    typeset=all_typeset[functionid];

    versionset=(int*)calloc(localidx+vregsize,sizeof(int));
    Bucket *domtree=init_domtree(cfg->blocknum);
    alldomtree[functionid]=domtree;
    phistack *tempphi=init_phistack(localidx+vregsize);
    for(int i=1;i<cfg->blocknum;i++){//入口块不要
        domtree->bucket[idom[i]][domtree->pernum[idom[i]]++]=i;
    }
    for(int i=0;i<localidx+vregsize;i++){
        push_phi(tempphi,i);//初始版本压入
    }
    dfs_recall(cfg,tempphi,domtree,0,vregsize,localidx);
    all_version_statistics[functionid]=versionset;
    // free(domtree->pernum);
    // for(int i=0;i<cfg->blocknum;i++){
    //     free(domtree->bucket[i]);
    // }
    // free(domtree->bucket);
    // free(domtree);
    for(int i=0;i<vregsize+localidx;i++){
        free(tempphi->phiver[i]);
    }
    free(tempphi->phiver);
    free(tempphi->vernum);
    free(tempphi);
    free(recall_ifsign);
}