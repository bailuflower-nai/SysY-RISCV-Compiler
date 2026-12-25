#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Symbolset symbolset;
extern Tacset tacset;
extern Label label;
extern int **all_version_statistics;

int **dce_usenum;//第一坐标是reg号，第二坐标是version
bool *ifdelete;//tacset的标记，phi定义立刻删除

Tac *dce_tac;
int dce_tacnum=0;

bool *pure_function_analysis;

void construct_usenum(CFG *cfg){
    for(int i=0;i<cfg->blocknum;i++){
        Bblock *curblock=&(cfg->bblock[i]);
        Phiset *curphiset=&(curblock->phiset);
        for(int j=0;j<curphiset->phinum;j++){
            phi *curphi=&(curphiset->phicode[j]);
            if(curphi->argset){
                for(int k=0;k<curblock->frontnum;k++){
                    if(curphi->argset[k].optype==OPreg)dce_usenum[curphi->argset[k].regid][curphi->argset[k].version]++;
                }
            }
        }
        for(int j=curblock->startcode;j<=curblock->endcode;j++){
            Tac *curtac=&(tacset.taccode[j]);
            switch(curtac->irop){
                case IRgoto:case IRlabel:case IRparam:break;
                case IRbr:
                if(curtac->rst.optype==OPreg)dce_usenum[curtac->rst.regid][curtac->rst.version]++;
                break;
                case IRadd:case IRmul:case IRdiv:case IRsub:case IRmod:case IRequal:case IRnequal:
                case IRless:case IRmore:case IRlequal:case IRmequal: 
                if(curtac->opd1.optype==OPreg)dce_usenum[curtac->opd1.regid][curtac->opd1.version]++;
                if(curtac->opd2.optype==OPreg)dce_usenum[curtac->opd2.regid][curtac->opd2.version]++;
                break;
                case IRads:
                if(curtac->opd1.optype==OPreg)dce_usenum[curtac->opd1.regid][curtac->opd1.version]++;
                if(curtac->opd2.optype==OPreg)dce_usenum[curtac->opd2.regid][curtac->opd2.version]++;
                break;
                case IRstore:
                if(curtac->opd1.optype==OPreg)dce_usenum[curtac->opd1.regid][curtac->opd1.version]++;
                if(curtac->opd2.optype==OPreg)dce_usenum[curtac->opd2.regid][curtac->opd2.version]++;
                if(curtac->rst.optype==OPreg)dce_usenum[curtac->rst.regid][curtac->rst.version]++;
                break;
                case IRmov:case IRreturn:case IRload:case IRarg:
                if(curtac->opd1.optype==OPreg)dce_usenum[curtac->opd1.regid][curtac->opd1.version]++;break;
                default:break;
            }
        }
    }
}

void update_phiset(Bblock *curblock,int *endflag){
    Phiset *curphiset=&(curblock->phiset);
    bool *tempdelete=(bool*)calloc(curphiset->phinum,sizeof(bool));
    bool flag=0;
    for(int i=0;i<curphiset->phinum;i++){
        phi *curphi=&(curphiset->phicode[i]);
        if(dce_usenum[curphi->phiid.regid][curphi->phiid.version]==0){//实际上常量值的argset在lattice阶段就被清空了
            if(curphi->argset){
                for(int j=0;j<curblock->frontnum;j++){
                    if(curphi->argset[j].optype==OPreg)dce_usenum[curphi->argset[j].regid][curphi->argset[j].version]--;
                }
            }
            *endflag=1;
            flag=true;
            tempdelete[i]=true;
        }
    }
    if(flag){
        phi *newphiset=(phi*)malloc(sizeof(phi)*(curphiset->phinum));
        int newnum=0;
        for(int i=0;i<curphiset->phinum;i++){
            if(tempdelete[i]==false)newphiset[newnum++]=curphiset->phicode[i];
        }
        curphiset->phinum=newnum;
        phi *temp=curphiset->phicode;
        curphiset->phicode=newphiset;
        free(temp);
    }
    free(tempdelete);
}

void sign_delete(CFG *cfg){
    int endflag=1;
    bool *argset=(bool*)calloc(tacset.codenum,sizeof(bool));
    while(endflag){
        endflag=0;
        for(int i=0;i<cfg->blocknum;i++){
            Bblock *curblock=&(cfg->bblock[i]);
            update_phiset(curblock,&endflag);
            for(int j=curblock->startcode;j<=curblock->endcode;j++){
                Tac *curtac=&(tacset.taccode[j]);
                if(ifdelete[j])continue;
                switch(curtac->irop){
                    case IRnull:ifdelete[j]=true;break;
                    case IRgoto:case IRlabel:case IRbr:case IRparam:case IRreturn:case IRarg:case IRstore:break;//数组操作后面专门优化
                    case IRadd:case IRmul:case IRdiv:case IRsub:case IRmod:case IRequal:case IRnequal:
                    case IRless:case IRmore:case IRlequal:case IRmequal: case IRads:
                    if(dce_usenum[curtac->rst.regid][curtac->rst.version]==0){
                        if(curtac->opd1.optype==OPreg)dce_usenum[curtac->opd1.regid][curtac->opd1.version]--;
                        if(curtac->opd2.optype==OPreg)dce_usenum[curtac->opd2.regid][curtac->opd2.version]--;
                        ifdelete[j]=true;
                        endflag=1;
                    }
                    break;
                    case IRmov:case IRload:
                    if(dce_usenum[curtac->rst.regid][curtac->rst.version]==0){
                        if(curtac->opd1.optype==OPreg)dce_usenum[curtac->opd1.regid][curtac->opd1.version]--;
                        ifdelete[j]=true;
                        endflag=1;
                    }
                    break;
                    case IRcall:
                    int funlabel=curtac->opd1.data.labelads;
                    if(funlabel<=-1 && funlabel>=-8){//一个参数调用
                        for(int k=j;k>=curblock->startcode;k--){
                            Tac *temp=&(tacset.taccode[k]);
                            if(temp->irop==IRarg){
                                if(argset[k])continue;//被标记了
                                argset[k]=true;//标记一个即可
                                break;
                            }
                        }
                    }
                    else if(funlabel==-9 || funlabel==-10){
                        int index=2;
                        for(int k=j;k>=curblock->startcode;k--){
                            Tac *temp=&(tacset.taccode[k]);
                            if(temp->irop==IRarg){
                                if(argset[k])continue;//被标记了
                                argset[k]=true;//标记一个即可
                                index--;
                                if(index==0)break;
                            }
                        }                
                    }
                    else if(funlabel>-1){//不是系统函数调用
                        int notarrry=1;
                        int which_fun=-1;
                        for(int k=0;k<roughbb.funcnum;k++){
                            if(roughbb.funcsymbolset[k]->infor.func.funclabel==funlabel){
                                which_fun=k;
                            }
                        }
                        if(roughbb.funcsymbolset[which_fun]->type.base==Svoid){
                            int paramidx=roughbb.funcsymbolset[which_fun]->type.nfparam;
                            for(int k=j;k>=curblock->startcode;k--){
                                Tac *temp=&(tacset.taccode[k]);
                                if(temp->irop==IRarg){
                                    if(argset[k])continue;//被标记了
                                    argset[k]=true;//标记一个即可
                                    paramidx--;
                                    if(paramidx==0)break;
                                }
                            }   
                            break;//功能函数不能删
                        }
                        if(pure_function_analysis[which_fun]){
                            int paramidx=roughbb.funcsymbolset[which_fun]->type.nfparam;
                            for(int k=j;k>=curblock->startcode;k--){
                                Tac *temp=&(tacset.taccode[k]);
                                if(temp->irop==IRarg){
                                    if(argset[k])continue;//被标记了
                                    argset[k]=true;//标记一个即可
                                    paramidx--;
                                    if(paramidx==0)break;
                                }
                            }   
                            break;//函数不纯
                        }
                        for(int k=0;k<roughbb.funcsymbolset[which_fun]->type.nfparam;k++){
                            int ads=roughbb.funcsymbolset[which_fun]->infor.func.fparamset[k];
                            if(symbolset.sets[ads].type.ndim){
                                notarrry=0;
                                break;
                            }
                        }
                        if(notarrry){//这里缺乏审查机制，没有处理好函数嵌套
                            if(dce_usenum[curtac->rst.regid][curtac->rst.version]==0){
                                ifdelete[j]=true;
                                int paramidx=roughbb.funcsymbolset[which_fun]->type.nfparam;
                                for(int temp=j;temp>=curblock->startcode;temp--){
                                    if(paramidx==0)break;
                                    if(tacset.taccode[temp].irop==IRarg){
                                        if(argset[temp])continue;
                                        ifdelete[temp]=true;
                                        paramidx--;
                                    }
                                }
                                endflag=1;
                            }
                        }
                        else{
                            int paramidx=roughbb.funcsymbolset[which_fun]->type.nfparam;
                            for(int k=j;k>=curblock->startcode;k--){
                                Tac *temp=&(tacset.taccode[k]);
                                if(temp->irop==IRarg){
                                    if(argset[k])continue;//被标记了
                                    argset[k]=true;//标记一个即可
                                    paramidx--;
                                    if(paramidx==0)break;
                                }
                            }   
                        }
                    }
                    break;
                    default:break;
                }
            }
        }
    }
    free(argset);
}

void reconstruct_tacset(CFG *cfg){
    int *newstartcode=(int*)malloc(sizeof(int)*(cfg->blocknum));
    int *newendcode=(int*)malloc(sizeof(int)*(cfg->blocknum));
    
    for(int i=0;i<cfg->blocknum;i++){
        newstartcode[i]=dce_tacnum;
        Bblock *curblock=&(cfg->bblock[i]);
        for(int j=curblock->startcode;j<=curblock->endcode;j++){
            Tac curtac=tacset.taccode[j];
            if(ifdelete[j])continue;
            dce_tac[dce_tacnum++]=curtac;
        }
        newendcode[i]=dce_tacnum-1;
    }
    for(int i=0;i<cfg->blocknum;i++){
        label.labelset[cfg->bblock[i].blocklabel]=newstartcode[i];
        cfg->bblock[i].startcode=newstartcode[i];
        cfg->bblock[i].endcode=newendcode[i];
    }

    free(newstartcode);
    free(newendcode);
}

void DCE(){
    ifdelete=(bool*)calloc(tacset.codenum,sizeof(bool));
    dce_tac=(Tac*)malloc(sizeof(Tac)*(tacset.codenum));
    dce_tacnum=0;
    
    //纯度分析
    pure_function_analysis=(bool*)calloc(roughbb.funcnum,sizeof(bool));
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        for(int j=0;j<cfg->blocknum;j++){
            Bblock *curblock=&(cfg->bblock[j]);
            for(int k=curblock->startcode;k<=curblock->endcode;k++){
                Tac *curtac=&(tacset.taccode[k]);
                if(curtac->opd1.optype==OPvar){
                    int ads=curtac->opd1.data.symbolads;
                    if(symbolset.sets[ads].infor.var.ifglobal){
                        pure_function_analysis[i]=true;
                        break;
                    }
                }
                if(curtac->opd2.optype==OPvar){
                    int ads=curtac->opd2.data.symbolads;
                    if(symbolset.sets[ads].infor.var.ifglobal){
                        pure_function_analysis[i]=true;
                        break;
                    }
                }
                if(curtac->rst.optype==OPvar){
                    int ads=curtac->rst.data.symbolads;
                    if(symbolset.sets[ads].infor.var.ifglobal){
                        pure_function_analysis[i]=true;
                        break;
                    }
                }
                if(curtac->irop==IRcall && curtac->opd1.data.labelads<0){
                    pure_function_analysis[i]=true;
                    break;//有系统函数调用的也不纯
                }
            }
        }
    }
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
        int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;

        dce_usenum=(int**)malloc(sizeof(int*)*(vregsize+localidx));

        for(int j=0;j<vregsize+localidx;j++){
            dce_usenum[j]=(int*)calloc(all_version_statistics[i][j],sizeof(int));
        }
        construct_usenum(cfg);
        sign_delete(cfg);
        reconstruct_tacset(cfg);
        
        for(int j=0;j<vregsize+localidx;j++)free(dce_usenum[j]);
        free(dce_usenum);
    }

    Tac *temp=tacset.taccode;
    tacset.taccode=dce_tac;
    tacset.codenum=dce_tacnum;
    free(temp);
    free(ifdelete);
    for(int i=0;i<tacset.codenum;i++){
        if(tacset.taccode[i].irop==IRlabel){
            int cur=tacset.taccode[i].opd1.data.labelads;
            label.labelset[cur]=i;
        }
    }
}