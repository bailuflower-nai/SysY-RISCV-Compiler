#include "Basic_datastructure.h"

extern Tacset tacset;
extern Symbolset symbolset;
extern Roughbb roughbb;
extern Label label;

void Function_elim(int *ifchange){
    bool *if1=(bool*)calloc(roughbb.funcnum,sizeof(bool));
    bool have1=false;
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        if(cfg->blocknum==1){
            if1[i]=true;
            have1=true;
        }
    }

    if(have1){//对block1函数的内联
        int endflag=1;
        while(endflag){
            endflag=0;
            int *argset=(int*)calloc(tacset.codenum,sizeof(int));
            for(int i=0;i<roughbb.funcnum;i++){
                if(if1[i])continue;//如果是block1函数就跳过
                CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
                int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
                int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;
                for(int j=0;j<cfg->blocknum;j++){
                    Bblock *curblock=&(cfg->bblock[j]);
                    for(int k=curblock->startcode;k<=curblock->endcode;k++){
                        Tac *curtac=&(tacset.taccode[k]);
                        if(curtac->irop==IRcall){
                            int funlabel=curtac->opd1.data.labelads;
                            if(funlabel>=-8 && funlabel<=-4){//系统函数暂时不内联，要内联可以到asm
                                for(int temp=k;temp>=curblock->startcode;temp--){
                                    Tac *argtac=&(tacset.taccode[temp]);
                                    if(argtac->irop==IRarg){
                                        if(argset[temp])continue;
                                        argset[temp]=k;
                                        break;
                                    }
                                }
                            }
                            else if(funlabel<=-9 && funlabel>=-10){
                                int index=2;
                                for(int temp=k;temp>=curblock->startcode;temp--){
                                    if(!index)break;
                                    Tac *argtac=&(tacset.taccode[temp]);
                                    if(argtac->irop==IRarg){
                                        if(argset[temp])continue;
                                        argset[temp]=k;
                                        index--;
                                    }
                                }
                            }
                            else{
                                int which_fun=-1;
                                int paramidx=0;
                                for(int temp=0;temp<roughbb.funcnum;temp++){
                                    if(roughbb.funcsymbolset[temp]->infor.func.funclabel==funlabel){
                                        which_fun=temp;
                                        paramidx=roughbb.funcsymbolset[temp]->type.nfparam;
                                        break;
                                    }
                                }
                                if(!if1[which_fun]){
                                    for(int temp=k;temp>=curblock->startcode;temp--){
                                        if(!paramidx)break;
                                        Tac *argtac=&(tacset.taccode[temp]);
                                        if(argtac->irop==IRarg){
                                            if(argset[temp])continue;
                                            argset[temp]=k;
                                            paramidx--;
                                        }
                                    }
                                }
                                else{//只有一个block的功能函数，直接内联
                                    int *curarg=(int*)malloc(sizeof(int)*paramidx);//向上收集arg
                                    for(int temp=k;temp>=curblock->startcode;temp--){
                                        if(!paramidx)break;
                                        if(tacset.taccode[temp].irop==IRarg){
                                            if(argset[temp])continue;
                                            curarg[paramidx-1]=temp;//用temp在后续的复制可以控制是否复制arg
                                            argset[temp]=k;
                                            paramidx--;
                                        }
                                    }//收集完毕，现在对这个函数进行vregsize和localidx修改
                                    paramidx=roughbb.funcsymbolset[which_fun]->type.nfparam;//恢复

                                    int addvreg=roughbb.funcsymbolset[which_fun]->infor.func.vregnum;
                                    int addlocal=roughbb.funcsymbolset[which_fun]->infor.func.localnum;
                                    roughbb.funcsymbolset[i]->infor.func.localnum+=addlocal;
                                    roughbb.funcsymbolset[i]->infor.func.vregnum+=addvreg;
                                    //现在要收集param对应的寄存器，直接把arg转为mov，param丢掉，然后复制，然后break，每次只内联一个，因为要更新tac，保险一点
                                    //幸运的是，block1不会增加block数，做block2会增加一个block，不过最后也是fall
                                    CFG *whichcfg=roughbb.funcsymbolset[which_fun]->infor.func.funcfg;
                                    Tac *paramtac=(Tac*)malloc(sizeof(Tac)*paramidx);
                                    int count=0;
                                    for(int temp=whichcfg->bblock[0].startcode;temp<=whichcfg->bblock[0].endcode;temp++){
                                        if(count==paramidx)break;
                                        if(tacset.taccode[temp].irop==IRparam)paramtac[count++]=tacset.taccode[temp];
                                    }//收集完毕
                                    Tac *newtacset=(Tac*)malloc(sizeof(Tac)*(tacset.codenum+whichcfg->bblock[0].endcode-whichcfg->bblock[0].startcode+1));
                                    int newtacnum=0;
                                    for(int temp=0;temp<roughbb.funcnum;temp++){//首先需要知道替换发生在cfgi，taccodek，在此之前tac相对位置不会变，只有arg会变为mov
                                        CFG *curcfg=roughbb.funcsymbolset[temp]->infor.func.funcfg;
                                        int *newstart=(int*)malloc(sizeof(int)*curcfg->blocknum);
                                        int *newend=(int*)malloc(sizeof(int)*curcfg->blocknum);
                                        if(temp!=i){
                                            for(int ti=0;ti<curcfg->blocknum;ti++){
                                                Bblock *tiblock=&(curcfg->bblock[ti]);
                                                newstart[ti]=newtacnum;
                                                for(int m=tiblock->startcode;m<=tiblock->endcode;m++){
                                                    newtacset[newtacnum++]=tacset.taccode[m];
                                                }
                                                newend[ti]=newtacnum-1;
                                            }
                                            for(int ti=0;ti<curcfg->blocknum;ti++){
                                                curcfg->bblock[ti].startcode=newstart[ti];
                                                curcfg->bblock[ti].endcode=newend[ti];
                                                label.labelset[newtacset[newstart[ti]].opd1.data.labelads]=newstart[ti];
                                            }
                                            free(newend);
                                            free(newstart);
                                        }
                                        else{
                                            int change=0;
                                            for(int ti=0;ti<curcfg->blocknum;ti++){
                                                Bblock *tiblock=&(curcfg->bblock[ti]);
                                                newstart[ti]=newtacnum;
                                                for(int m=tiblock->startcode;m<=tiblock->endcode;m++){
                                                    Tac temptac=tacset.taccode[m];
                                                    if(temptac.irop==IRarg){
                                                        if(change<paramidx && m==curarg[change]){
                                                            temptac.irop=IRmov;
                                                            temptac.rst=paramtac[change].rst;
                                                            temptac.rst.regid+=vregsize;
                                                            change++;
                                                            newtacset[newtacnum++]=temptac;
                                                        }
                                                        else{
                                                            newtacset[newtacnum++]=temptac;
                                                        }
                                                    }
                                                    else if(temptac.irop==IRcall){
                                                        if(m==k){
                                                            for(int add=whichcfg->bblock[0].startcode;add<=whichcfg->bblock[0].endcode;add++){
                                                                if(tacset.taccode[add].irop==IRparam)continue;
                                                                if(tacset.taccode[add].irop==IRlabel)continue;
                                                                Tac addtac=tacset.taccode[add];
                                                                if(addtac.opd1.optype==OPreg)addtac.opd1.regid+=vregsize;
                                                                if(addtac.opd2.optype==OPreg)addtac.opd2.regid+=vregsize;
                                                                if(addtac.rst.optype==OPreg)addtac.rst.regid+=vregsize;
                                                                if(addtac.irop!=IRreturn){
                                                                    newtacset[newtacnum++]=addtac;
                                                                }
                                                                else{
                                                                    if(addtac.opd1.optype!=OPnull){
                                                                        addtac.irop=IRmov;
                                                                        addtac.rst=tacset.taccode[k].rst;//复制完毕
                                                                        newtacset[newtacnum++]=addtac;
                                                                    }
                                                                }
                                                            }
                                                        }
                                                        else{
                                                            newtacset[newtacnum++]=temptac;
                                                        }
                                                    }
                                                    else{
                                                        newtacset[newtacnum++]=temptac;
                                                    }
                                                }
                                                newend[ti]=newtacnum-1;
                                            }
                                            for(int ti=0;ti<curcfg->blocknum;ti++){
                                                curcfg->bblock[ti].startcode=newstart[ti];
                                                label.labelset[newtacset[newstart[ti]].opd1.data.labelads]=newstart[ti];
                                                curcfg->bblock[ti].endcode=newend[ti];
                                            }
                                            free(newend);
                                            free(newstart);
                                        }
                                    }//复制完毕
                                    tacset.codenum=newtacnum;
                                    Tac *temp=tacset.taccode;
                                    tacset.taccode=newtacset;
                                    free(temp);
                                    free(curarg);
                                    free(paramtac);
                                    *ifchange=1;
                                    endflag=1;
                                    break;
                                }
                            }
                        }
                    }
                    if(endflag)break;
                }
                if(endflag)break;
            }
            free(argset);
        }
        free(if1);
    }
}