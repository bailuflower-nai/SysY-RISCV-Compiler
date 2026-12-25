#include "IR/Local_optimization/active_analysis.h"

extern Roughbb roughbb;
extern Tacset tacset;
extern Symbolset symbolset;

void reg_ue_kill(Bblock curblock,Vector *curue,Vector *curkill,int vregsize){
    int start=curblock.startcode;
    int end=curblock.endcode;
    for(int i=start;i<=end;i++){
        Tac code=tacset.taccode[i];
        switch(code.irop){
            case IRadd:case IRmul:case IRsub:case IRdiv:case IRmod:case IRequal:case IRnequal:
            case IRless:case IRmore:case IRlequal:case IRmequal://这类计算不会用到局部变量
            addue(code.opd1,curkill,curue);
            addue(code.opd2,curkill,curue);
            addkill(code.rst,curkill);
            break;
            case IRmemset:
            addue(code.opd1,curkill,curue);
            addue(code.opd2,curkill,curue);
            break;
            case IRload:
            if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
            addkill(code.rst,curkill);
            break;
            case IRstore:
            addue(code.rst,curkill,curue);
            if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
            break;
            case IRads:
            if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
            addue(code.opd2,curkill,curue);
            addkill(code.rst,curkill);
            break;//opd2是偏移量
            case IRparam:addkill(code.rst,curkill);break;
            case IRmov:addue(code.opd1,curkill,curue);addkill(code.rst,curkill);break;
            case IRgoto:case IRlabel:break;
            case IRbr:addue(code.rst,curkill,curue);break;
            case IRcall:addkill(code.rst,curkill);break;
            case IRarg:addue(code.opd1,curkill,curue);break;
            case IRreturn:addue(code.opd1,curkill,curue);break;
            default:break;
        }
    }
}

int reg_iflive(int regid,Vector *temp,int vregsize){
    int reg=regid;
    int index=reg>>5;
    return temp->vector[index]>>(reg&31)&1u;
}

void reg_dfs(int id,int *visited,CFG *cfg,int *order,int *index){
    visited[id]=1;
    for(int i=0;i<cfg->bblock[id].backnum;i++){
        int backblockid=cfg->bblock[id].back[i];
        if(!visited[backblockid]){
            reg_dfs(backblockid,visited,cfg,order,index);
        }
    }
    order[(*index)++]=id;
}

void reg_liveness_analysis(CFG *cfg,int vregsize,Vector **liveout,Vector ** livein){
    Vector **UEvar=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
    Vector **Varkill=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
    for(int i=0;i<cfg->blocknum;i++){
        liveout[i]=Initvector(vregsize);
        livein[i]=Initvector(vregsize);
        UEvar[i]=Initvector(vregsize);
        Varkill[i]=Initvector(vregsize);
    }//initializing set
    for(int i=0;i<cfg->blocknum;i++){
        Bblock curblock=cfg->bblock[i];
        reg_ue_kill(curblock,UEvar[i],Varkill[i],vregsize);//提前算好,因为是固定的
    }
    int *order=(int*)calloc(cfg->blocknum,sizeof(int));
    int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
    int index=0;
    reg_dfs(0,visited,cfg,order,&index);
    free(visited);
    int endflag=1;
    Vector *tempinter=Initvector(vregsize);
    Vector *templive=Initvector(vregsize);
    while(endflag){
        endflag=0;
        for(int i=0;i<index;i++){
            init0_live(templive);
            for(int j=0;j<cfg->bblock[order[i]].backnum;j++){
                int backid=cfg->bblock[order[i]].back[j];
                vintersect(liveout[backid],Varkill[backid],tempinter);
                vunion(UEvar[backid],tempinter,tempinter);
                vunion(templive,tempinter,templive);
            }
            if(ifnotsame(templive,liveout[order[i]])){
                endflag=1;
                copy(templive,liveout[order[i]]);
            }
        }        
    }//现在liveout和livein稳定了
    for(int i=0;i<cfg->blocknum;i++){
        vintersect(liveout[i],Varkill[i],tempinter);
        vunion(UEvar[i],tempinter,livein[i]);
    }
    free(order);
    free(tempinter->vector);
    free(tempinter);
    free(templive->vector);
    free(templive);
    for(int i=0;i<cfg->blocknum;i++){
        free(UEvar[i]->vector);
        free(UEvar[i]);
        free(Varkill[i]->vector);
        free(Varkill[i]);
    }
    free(UEvar);
    free(Varkill);
}

typedef enum{
    t,s,a,ft,fs,fa
}Regkind;

typedef struct{
    int vregid;
    int startcode;
    int endcode;
    Regkind regkind;
    union{
    enum{s0,s1,s2,s3,s4,s5,s6,s7,s8,s9,s10,s11}s;
    enum{t0,t1,t2,t3,t4,t5,t6}t;
    enum{a0,a1,a2,a3,a4,a5,a6,a7}a;
    enum{ft0,ft1,ft2,ft3,ft4,ft5,ft6,ft7,ft8,ft9,ft10,ft11}ft;
    enum{fs0,fs1,fs2,fs3,fs4,fs5,fs6,fs7,fs8,fs9,fs10,fs11}fs;
    enum{fa0,fa1,fa2,fa3,fa4,fa5,fa6,fa7}fa;
    }Reg;
    int spill;
    bool ifcross_call;
    bool ifspill;
    bool ifdead;
    int iffloat;
}Vreg;

Vreg **all_vregset;

typedef struct{
    int frame_size;
    int *s_save_offset;
    int *fs_save_offset;
    bool ifra;
    int ra_offset;
    int fp_offset;
}Prologue;

Prologue **all_prologue;

int *all_callcodenum;

int *sreg;
int *treg;
int *areg;

int *fsreg;
int *ftreg;

int reg_cmp_inc(const void *a,const void *b){
    const int starta=(*(const Vreg*)a).startcode;
    const int startb=(*(const Vreg*)b).startcode;
    return starta-startb;
}

int re_reg_cmp_inc(const void *a,const void *b){
    const int rega=(*(const Vreg*)a).vregid;
    const int regb=(*(const Vreg*)b).vregid;
    return rega-regb;
}

Vreg* reg_analysis(CFG *cfg,int cfgid){
    int vregsize=roughbb.funcsymbolset[cfgid]->infor.func.vregnum;
    int spillnum=0;

    sreg=(int*)malloc(sizeof(int)*12);
    memset(sreg,-1,sizeof(int)*12);
    int maxend_sreg=-1;//用来记录当前s寄存器的最大end位置，决定溢出时谁溢出
    treg=(int*)malloc(sizeof(int)*7);
    memset(treg,-1,sizeof(int)*7);

    fsreg=(int*)malloc(sizeof(int)*12);
    memset(fsreg,-1,sizeof(int)*12);
    int maxend_fsreg=-1;
    ftreg=(int*)malloc(sizeof(int)*12);
    memset(ftreg,-1,sizeof(int)*12);

    int callcodevolume=10;
    int callcodenum=0;
    int *callcode=(int*)malloc(sizeof(int)*callcodevolume);
    Vreg *vregset=(Vreg*)malloc(sizeof(Vreg)*vregsize);
    for(int i=0;i<vregsize;i++){
        vregset[i].vregid=i;
        vregset[i].startcode=-1;vregset[i].endcode=-1;
        vregset[i].spill=-1;
        vregset[i].ifcross_call=false;
        vregset[i].ifspill=false;
        vregset[i].ifdead=false;
        vregset[i].iffloat=-1;
        vregset[i].Reg.fa=-1;
        vregset[i].Reg.fs=-1;
        vregset[i].Reg.ft=-1;
        vregset[i].Reg.s=-1;
        vregset[i].Reg.t=-1;
    }
    for(int i=0;i<cfg->blocknum;i++){
        Bblock *curblock=&(cfg->bblock[i]);
        for(int j=curblock->startcode;j<=curblock->endcode;j++){
            Tac *curtac=&(tacset.taccode[j]);
            if(curtac->irop==IRcall){
                if(callcodenum>=callcodevolume){
                    callcodevolume*=2;
                    callcode=realloc(callcode,sizeof(int)*callcodevolume);
                }
                callcode[callcodenum++]=j;
            }
        }
    }

    all_callcodenum[cfgid]=callcodenum;
    //计算出了所有call函数的位置,接下来计算各虚拟寄存器的生存区间
    bool *argset=(bool*)calloc(tacset.codenum,sizeof(bool));
    for(int i=0;i<cfg->blocknum;i++){
        Bblock *curblock=&(cfg->bblock[i]);

        for(int j=curblock->startcode;j<=curblock->endcode;j++){
            Tac *curtac=&(tacset.taccode[j]);
            switch(curtac->irop){
                case IRadd:case IRmul:case IRsub:case IRdiv:case IRmod:case IRequal:case IRnequal:
                case IRless:case IRmore:case IRlequal:case IRmequal: 
                if(curtac->opd1.optype==OPreg)vregset[curtac->opd1.regid].endcode=j;
                if(curtac->opd2.optype==OPreg)vregset[curtac->opd2.regid].endcode=j;
                if(curtac->rst.optype==OPreg){
                    //if(vregset[curtac->rst.regid].vregid==-1)vregset[curtac->rst.regid].vregid=curtac->rst.regid;
                    if(vregset[curtac->rst.regid].startcode==-1)vregset[curtac->rst.regid].startcode=j;
                    if(vregset[curtac->rst.regid].endcode<j)vregset[curtac->rst.regid].endcode=j;
                    if(vregset[curtac->rst.regid].iffloat==-1)vregset[curtac->rst.regid].iffloat=(curtac->rst.regtype==regint?0:1);
                }
                break;
                case IRmemset:
                if(curtac->opd1.optype==OPreg)vregset[curtac->opd1.regid].endcode=j;
                if(curtac->opd2.optype==OPreg)vregset[curtac->opd2.regid].endcode=j;
                break;
                case IRload:
                if(curtac->opd1.optype==OPreg)vregset[curtac->opd1.regid].endcode=j;
                if(curtac->rst.optype==OPreg){
                    //if(vregset[curtac->rst.regid].vregid==-1)vregset[curtac->rst.regid].vregid=curtac->rst.regid;
                    if(vregset[curtac->rst.regid].startcode==-1)vregset[curtac->rst.regid].startcode=j;
                    vregset[curtac->rst.regid].endcode=j;
                    if(vregset[curtac->rst.regid].iffloat==-1){
                        if(curtac->opd1.optype==OPvar){
                            if(symbolset.sets[curtac->opd1.data.symbolads].type.ndim)vregset[curtac->rst.regid].iffloat=0;
                            else vregset[curtac->rst.regid].iffloat=(symbolset.sets[curtac->opd1.data.symbolads].type.base==Sfloat);
                        }
                        else if(curtac->opd1.optype==OPreg)vregset[curtac->rst.regid].iffloat=(curtac->rst.regtype==regfloat);
                    }
                }
                break;
                case IRstore:
                if(curtac->opd1.optype==OPreg)vregset[curtac->opd1.regid].endcode=j;
                if(curtac->rst.optype==OPreg)vregset[curtac->rst.regid].endcode=j;
                break;
                case IRads:
                if(curtac->opd1.optype==OPreg)vregset[curtac->opd1.regid].endcode=j;
                if(curtac->opd2.optype==OPreg)vregset[curtac->opd2.regid].endcode=j;
                if(curtac->rst.optype==OPreg){
                    //if(vregset[curtac->rst.regid].vregid==-1)vregset[curtac->rst.regid].vregid=curtac->rst.regid;
                    if(vregset[curtac->rst.regid].startcode==-1)vregset[curtac->rst.regid].startcode=j;
                    if(vregset[curtac->rst.regid].endcode<j)vregset[curtac->rst.regid].endcode=j;
                    if(vregset[curtac->rst.regid].iffloat==-1)vregset[curtac->rst.regid].iffloat=(curtac->rst.regtype==regint?0:1);
                }
                break;
                case IRparam:
                if(curtac->rst.optype==OPreg){
                    // if(vregset[curtac->rst.regid].vregid==-1){
                        vregset[curtac->rst.regid].vregid=curtac->rst.regid;
                        int paramindex=curtac->opd1.data.constint;
                        int paramads=roughbb.funcsymbolset[cfgid]->infor.func.fparamset[paramindex];
                        symbolset.sets[paramads].infor.var.offset=curtac->rst.regid;//绑定
                        if(symbolset.sets[paramads].type.ndim){
                            vregset[curtac->rst.regid].endcode=cfg->bblock[cfg->blocknum-1].endcode;
                        }
                        if(vregset[curtac->rst.regid].iffloat==-1){
                            int paramads=roughbb.funcsymbolset[cfgid]->infor.func.fparamset[curtac->opd1.data.constint];
                            if(symbolset.sets[paramads].type.ndim || curtac->rst.regtype==regint)vregset[curtac->rst.regid].iffloat=0;
                            else vregset[curtac->rst.regid].iffloat=1;
                    }
                    if(vregset[curtac->rst.regid].startcode==-1)vregset[curtac->rst.regid].startcode=j;
                    // }
                }
                break;
                case IRmov:
                if(curtac->opd1.optype==OPreg)vregset[curtac->opd1.regid].endcode=j;
                if(curtac->rst.optype==OPreg){
                    //if(vregset[curtac->rst.regid].vregid==-1)vregset[curtac->rst.regid].vregid=curtac->rst.regid;
                    if(vregset[curtac->rst.regid].startcode==-1)vregset[curtac->rst.regid].startcode=j;
                    if(vregset[curtac->rst.regid].endcode<j)vregset[curtac->rst.regid].endcode=j;
                    if(vregset[curtac->rst.regid].iffloat==-1)vregset[curtac->rst.regid].iffloat=(curtac->rst.regtype==regint?0:1);
                }
                break;
                case IRbr:
                if(curtac->rst.optype==OPreg)vregset[curtac->rst.regid].endcode=j;
                break;
                case IRcall:
                int funlabel=curtac->opd1.data.labelads;
                if(funlabel<0){//系统函数，向上搜寻参数
                    if(funlabel==-4 || funlabel==-5 || funlabel==-6 || funlabel==-7 || funlabel==-8){//getarray,getfarray,putint,putch,putfloat,向前找一个
                        for(int k=j;k>=curblock->startcode;k--){
                            if(tacset.taccode[k].irop==IRarg){
                                if(argset[k])continue;
                                if(tacset.taccode[k].opd1.optype==OPreg){
                                    vregset[tacset.taccode[k].opd1.regid].endcode=j;
                                }
                                argset[k]=true;
                                break;
                            }
                        }
                    }
                    else if(funlabel==-9 || funlabel==-10){//putarray,putfarray
                        int index=2;
                        while(index){
                            for(int k=j;k>=curblock->startcode;k--){
                                if(tacset.taccode[k].irop==IRarg){
                                    if(argset[k])continue;
                                    if(tacset.taccode[k].opd1.optype==OPreg){
                                        vregset[tacset.taccode[k].opd1.regid].endcode=j;
                                    }
                                    argset[k]=true;
                                    index--;
                                    break;
                                }
                            }
                        }
                    }
                }
                else if(funlabel){//处理自己的函数
                    int which_fun=-1;
                    int argnum=0;
                    for(int k=0;k<roughbb.funcnum;k++){
                        if(roughbb.funcsymbolset[k]->infor.func.funclabel==funlabel){
                            which_fun=k;
                            argnum=roughbb.funcsymbolset[which_fun]->type.nfparam;
                        }
                    }
                    while(argnum){
                        for(int k=j;k>=curblock->startcode;k--){
                            if(tacset.taccode[k].irop==IRarg){
                                if(argset[k])continue;
                                if(tacset.taccode[k].opd1.optype==OPreg){
                                    vregset[tacset.taccode[k].opd1.regid].endcode=j;
                                }
                                argset[k]=true;
                                argnum--;
                                break;
                            }
                        }
                    }
                }
                if(curtac->rst.optype==OPreg){
                    //if(vregset[curtac->rst.regid].vregid==-1)vregset[curtac->rst.regid].vregid=curtac->rst.regid;
                    if(vregset[curtac->rst.regid].startcode==-1)vregset[curtac->rst.regid].startcode=j;
                    if(vregset[curtac->rst.regid].endcode<j)vregset[curtac->rst.regid].endcode=j;
                    if(curtac->rst.regtype!=regvoid)if(vregset[curtac->rst.regid].iffloat==-1)vregset[curtac->rst.regid].iffloat=(curtac->rst.regtype==regint?0:1);
                }
                break;
                case IRarg:
                if(curtac->opd1.optype==OPreg){
                    vregset[curtac->opd1.regid].endcode=-1;
                }
                break;
                case IRreturn:
                if(curtac->opd1.optype==OPreg)vregset[curtac->opd1.regid].endcode=j;
                break;
                default:break;
            }
        }
    }
    free(argset);
    //这是初步计算的结果
    Vector **liveout=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
    Vector **livein=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));

    reg_liveness_analysis(cfg,vregsize,liveout,livein);

    // for(int j=0;j<cfg->blocknum;j++){
    //     printf("liveoutid%d:",j);
    //     for(int k=0;k<vregsize;k++)printf("%d",ifkilled(liveout[j],k));
    //     printf("\n");
    // }

    // for(int j=0;j<cfg->blocknum;j++){
    //     printf("liveinid%d:",j);
    //     for(int k=0;k<vregsize;k++)printf("%d",ifkilled(livein[j],k));
    //     printf("\n");
    // }

    for(int i=0;i<vregsize;i++){//对每个vreg实际的endcode做精确判断
        for(int j=0;j<cfg->blocknum;j++){
            if(reg_iflive(i,livein[j],vregsize)){
                if(vregset[i].startcode>cfg->bblock[j].startcode)vregset[i].startcode=cfg->bblock[j].startcode;
            }
            if(reg_iflive(i,liveout[j],vregsize)){
                if(vregset[i].endcode<cfg->bblock[j].endcode)vregset[i].endcode=cfg->bblock[j].endcode;
            }
        }
    }
    for(int i=0;i<cfg->blocknum;i++){
        free(liveout[i]);
        free(livein[i]);
    }
    free(liveout);
    free(livein);

    // for(int i=0;i<vregsize;i++){
    //     printf("reg:%d  startcode%d,  endcode:%d\n",vregset[i].vregid,vregset[i].startcode,vregset[i].endcode);
    // }
    //标记是否是跨call变量
    for(int i=0;i<vregsize;i++){
        if(vregset[i].startcode==-1 || vregset[i].endcode<=vregset[i].startcode){
            vregset[i].ifdead=true;
            continue;
        }
        for(int j=0;j<callcodenum;j++){
            if(vregset[i].startcode<callcode[j] && vregset[i].endcode>callcode[j]){
                vregset[i].ifcross_call=true;
                break;
            }
        }
    }
    free(callcode);
    //开始分配
    for(int i=0;i<vregsize;i++){
        if(vregset[i].iffloat==-1)vregset[i].iffloat=0;
    }
    qsort(vregset,vregsize,sizeof(Vreg),reg_cmp_inc);//升序

    for(int i=0;i<vregsize;i++){
        Vreg *curreg=&(vregset[i]);

        if(curreg->startcode==-1 || curreg->endcode<=curreg->startcode)continue;//死变量直接跳，理论上不会有,有也大概率是void funcall设置的返回值

        if(curreg->iffloat==0){//整数
            int curstart=curreg->startcode;
            if(curreg->ifcross_call){//是跨call变量
                int endflag=1;
                if(endflag){
                    for(int j=1;j<12;j++){//驱逐
                        if(sreg[j]==-1)continue;
                        Vreg *tempreg=&(vregset[sreg[j]]);
                        if(tempreg->endcode<curstart)sreg[j]=-1;
                    }

                    for(int j=1;j<12;j++){//尝试s分配
                        if(sreg[j]!=-1)continue;
                        sreg[j]=i;
                        curreg->regkind=s;
                        curreg->Reg.s=j;
                        if(maxend_sreg==-1)maxend_sreg=j;//第一次分配,记录最大end位置，寄存器sj
                        else{
                            if(curreg->endcode>vregset[sreg[maxend_sreg]].endcode)maxend_sreg=j;
                        }
                        endflag=0;
                        break;
                    }
                }

                if(endflag){//s没分配成功，溢出,选maxend溢出
                    vregset[sreg[maxend_sreg]].ifspill=true;
                    sreg[maxend_sreg]=i;//现在当前分析i挤占了这个寄存器
                    curreg->regkind=s;
                    curreg->Reg.s=maxend_sreg;
                    maxend_sreg=1;
                    for(int j=2;j<12;j++){//更新maxend
                        if(sreg[j]==-1)continue;
                        if(vregset[sreg[j]].endcode>vregset[sreg[maxend_sreg]].endcode)maxend_sreg=j;
                    }
                }
            }
            else{//不是跨call变量，优先从t开始分配，如果t满了，就从s分配，如果s也满了，就到栈上
                int endflag=1;

                for(int j=0;j<4;j++){//驱逐
                    if(treg[j]==-1)continue;
                    Vreg *tempreg=&(vregset[treg[j]]);
                    if(tempreg->endcode<curstart)treg[j]=-1;
                }

                for(int j=0;j<4;j++){
                    if(treg[j]!=-1)continue;
                    treg[j]=i;
                    curreg->regkind=t;
                    curreg->Reg.t=j;
                    endflag=0;
                    break;
                }
                if(endflag){//t没分配成功，分配到s上
                    for(int j=1;j<12;j++){//驱逐
                        if(sreg[j]==-1)continue;
                        Vreg *tempreg=&(vregset[sreg[j]]);
                        if(tempreg->endcode<curstart)sreg[j]=-1;
                    }
                    for(int j=1;j<12;j++){
                        if(sreg[j]!=-1)continue;
                        sreg[j]=i;
                        curreg->regkind=s;
                        curreg->Reg.s=j;
                        if(maxend_sreg==-1)maxend_sreg=j;
                        else{
                            if(curreg->endcode>vregset[sreg[maxend_sreg]].endcode)maxend_sreg=j;
                        }
                        endflag=0;
                        break;
                    }
                }

                if(endflag){//s没分配成功，溢出,选maxend溢出
                    vregset[sreg[maxend_sreg]].ifspill=true;
                    sreg[maxend_sreg]=i;//现在当前分析i挤占了这个寄存器
                    curreg->regkind=s;
                    curreg->Reg.s=maxend_sreg;
                    maxend_sreg=1;
                    for(int j=2;j<12;j++){//更新maxend
                        if(sreg[j]==-1)continue;//理论不会有
                        if(vregset[sreg[j]].endcode>vregset[sreg[maxend_sreg]].endcode)maxend_sreg=j;
                    }
                }
            }
        }
        else if(curreg->iffloat==1){
            int curstart=curreg->startcode;
            if(curreg->ifcross_call){//是跨call变量
                int endflag=1;
                if(endflag){
                    for(int j=0;j<12;j++){//驱逐
                        if(fsreg[j]==-1)continue;
                        Vreg *tempreg=&(vregset[fsreg[j]]);
                        if(tempreg->endcode<curstart)fsreg[j]=-1;
                    }

                    for(int j=0;j<12;j++){//尝试s分配
                        if(fsreg[j]!=-1)continue;
                        fsreg[j]=i;
                        curreg->regkind=fs;
                        curreg->Reg.fs=j;
                        if(maxend_fsreg==-1)maxend_fsreg=j;//第一次分配,记录最大end位置，寄存器sj
                        else{
                            if(curreg->endcode>vregset[fsreg[maxend_fsreg]].endcode)maxend_fsreg=j;
                        }
                        endflag=0;
                        break;
                    }
                }

                if(endflag){//s没分配成功，溢出,选maxend溢出
                    vregset[fsreg[maxend_fsreg]].ifspill=true;
                    fsreg[maxend_fsreg]=i;//现在当前分析i挤占了这个寄存器
                    curreg->regkind=fs;
                    curreg->Reg.fs=maxend_fsreg;
                    maxend_fsreg=0;
                    for(int j=1;j<12;j++){//更新maxend
                        if(fsreg[j]==-1)continue;
                        if(vregset[fsreg[j]].endcode>vregset[fsreg[maxend_fsreg]].endcode)maxend_fsreg=j;
                    }
                }
            }
            else{//不是跨call变量，优先从t开始分配，如果t满了，就从s分配，如果s也满了，就到栈上
                int endflag=1;

                for(int j=0;j<10;j++){//驱逐
                    if(ftreg[j]==-1)continue;
                    Vreg *tempreg=&(vregset[ftreg[j]]);
                    if(tempreg->endcode<curstart)ftreg[j]=-1;
                }

                for(int j=0;j<10;j++){
                    if(ftreg[j]!=-1)continue;
                    ftreg[j]=i;
                    curreg->regkind=ft;
                    curreg->Reg.ft=j;
                    endflag=0;
                    break;
                }
                if(endflag){//t没分配成功，分配到s上
                    for(int j=0;j<12;j++){//驱逐
                        if(fsreg[j]==-1)continue;
                        Vreg *tempreg=&(vregset[fsreg[j]]);
                        if(tempreg->endcode<curstart)fsreg[j]=-1;
                    }

                    for(int j=0;j<12;j++){
                        if(fsreg[j]!=-1)continue;
                        fsreg[j]=i;
                        curreg->regkind=fs;
                        curreg->Reg.fs=j;
                        if(maxend_fsreg==-1)maxend_fsreg=j;
                        else{
                            if(curreg->endcode>vregset[fsreg[maxend_fsreg]].endcode)maxend_fsreg=j;
                        }
                        endflag=0;
                        break;
                    }
                }

                if(endflag){//s没分配成功，溢出,选maxend溢出
                    vregset[fsreg[maxend_fsreg]].ifspill=true;
                    fsreg[maxend_fsreg]=i;//现在当前分析i挤占了这个寄存器
                    curreg->regkind=fs;
                    curreg->Reg.fs=maxend_fsreg;
                    maxend_fsreg=0;
                    for(int j=1;j<12;j++){//更新maxend
                        if(fsreg[j]==-1)continue;//理论不会有
                        if(fsreg[j]==-1)continue;
                        if(vregset[fsreg[j]].endcode>vregset[fsreg[maxend_fsreg]].endcode)maxend_fsreg=j;
                    }
                }
            }
        }
    }

    // printf("functionid:%d\n",cfgid);
    // for(int i=0;i<vregsize;i++){
    //     Vreg *cur=&(vregset[i]);
    //     printf("regid:%d  ",cur->vregid);
    //     printf("%s  ",cur->ifcross_call?"is crosscall":"not crosscall");
    //     printf("%s  ",cur->ifspill?"spill":"notspill");
    //     printf("%s",cur->regkind==s?"s":cur->regkind==t?"t":(cur->regkind==fs?"fs":(cur->regkind==ft)?"ft":"none"));
    //     printf("%d",cur->regkind==s?cur->Reg.s:cur->regkind==t?cur->Reg.t:cur->regkind==fs?cur->Reg.fs:cur->Reg.ft);
    //     printf("\n");
    // }
    
    free(sreg);
    free(treg);
    free(fsreg);
    free(ftreg);
    qsort(vregset,vregsize,sizeof(Vreg),re_reg_cmp_inc);
    return vregset;
}


Prologue* pro_epi_analysis(CFG *cfg,int cfgid,Vreg *vregset){
    Prologue *prologue=(Prologue*)malloc(sizeof(Prologue));
    prologue->frame_size=0;
    prologue->s_save_offset=(int*)malloc(sizeof(int)*12);
    memset(prologue->s_save_offset,-1,sizeof(int)*12);
    prologue->fs_save_offset=(int*)malloc(sizeof(int)*12);
    memset(prologue->fs_save_offset,-1,sizeof(int)*12);
    prologue->ifra=false;

    Vreg **spillads=(Vreg**)malloc(sizeof(Vreg*)*10);//溢出寄存器
    int spillvolume=10;
    int spillnum=0;

    bool *s_reg=(bool*)calloc(12,sizeof(bool));
    int s_num=0;

    bool *fs_reg=(bool*)calloc(12,sizeof(bool));
    int fs_num=0;

    int vregsize=roughbb.funcsymbolset[cfgid]->infor.func.vregnum;
    for(int i=0;i<vregsize;i++){//开始统计要保存的s寄存器与溢出寄存器
        Vreg *curreg=&(vregset[i]);
        if(curreg->ifdead)continue;//这种变量会出现在函数的返回值
        if(curreg->ifspill){//如果溢出了
            if(spillnum>=spillvolume){
                spillvolume*=2;
                spillads=realloc(spillads,sizeof(Vreg*)*spillvolume);
            }
            spillads[spillnum++]=curreg;
        }
        else if(curreg->regkind==s){//没有溢出，如果是s,不需要跨call，因为t类也会临时存在这里
            int s_id=curreg->Reg.s;
            if(s_reg[s_id]==false){
                s_num++;
                s_reg[s_id]=true;
            }
        }
        else if(curreg->regkind==fs){
            int fs_id=curreg->Reg.fs;
            if(fs_reg[fs_id]==false){
                fs_num++;
                fs_reg[fs_id]=true;
            }
        }
    }

    prologue->frame_size+=16;//参数区

    for(int i=0;i<cfg->blocknum;i++){
        Bblock *curblock=&(cfg->bblock[i]);
        for(int j=curblock->startcode;j<=curblock->endcode;j++){
            Tac *curtac=&(tacset.taccode[j]);
            if((curtac->irop==IRstore && curtac->opd1.optype==OPvar) || (curtac->irop==IRads && curtac->opd1.optype==OPvar) || (curtac->irop==IRarg && curtac->opd1.optype==OPvar)){
                int ads=curtac->opd1.data.symbolads;
                if(symbolset.sets[ads].type.ndim && !symbolset.sets[ads].infor.var.ifglobal && !symbolset.sets[ads].infor.var.isparam){
                    if(symbolset.sets[ads].infor.var.offset!=-1)continue;
                    int size=1;
                    for(int j=0;j<symbolset.sets[ads].type.ndim;j++){
                        size*=symbolset.sets[ads].type.dim[j];
                    }//sysy只有int和float,32位
                    symbolset.sets[ads].infor.var.offset=prologue->frame_size;
                    prologue->frame_size+=size*4;
                }
            }
        }
    }

    int curoffset=prologue->frame_size;
    curoffset=(curoffset+7) & ~7;
    prologue->frame_size=curoffset;

    if(all_callcodenum[cfgid]){
        prologue->ifra=true;
        prologue->frame_size+=8;//分配给ra一个栈
    }
    prologue->frame_size+=8;//fp
    prologue->frame_size+=(s_num+fs_num+spillnum)*8;
    prologue->frame_size=(prologue->frame_size+15)&~15;//对齐
    //开始分配其余的
    for(int i=0;i<spillnum;i++){
        spillads[i]->spill=curoffset;
        curoffset+=8;
    }
    for(int i=1;i<12;i++){//s0征用为帧指针
        if(s_reg[i]){
            prologue->s_save_offset[i]=curoffset;
            curoffset+=8;
        }
    }
    for(int i=0;i<12;i++){
        if(fs_reg[i]){
            prologue->fs_save_offset[i]=curoffset;
            curoffset+=8;
        }
    }
    if(prologue->ifra){
        prologue->ra_offset=curoffset;
        curoffset+=8;
    }
    prologue->fp_offset=curoffset;

    free(spillads);
    free(s_reg);
    free(fs_reg);

    return prologue;
}

void Reg_allocation(){
    all_callcodenum=(int*)malloc(sizeof(int)*roughbb.funcnum);
    all_vregset=(Vreg**)malloc(sizeof(Vreg*)*(roughbb.funcnum));
    all_prologue=(Prologue**)malloc(sizeof(Prologue*)*(roughbb.funcnum));
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        all_vregset[i]=reg_analysis(cfg,i);

        all_prologue[i]=pro_epi_analysis(cfg,i,all_vregset[i]);
    }
    free(all_callcodenum);
}
