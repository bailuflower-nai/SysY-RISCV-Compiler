#include "IR/Local_optimization/active_analysis.h"
extern Roughbb roughbb;
extern Symbolset symbolset;
extern Tacset tacset;

void ssa_addlocalvar_ue(IRoperand opd,int vregsize,Vector *vec,Vector *varkill,int *localsymbolads){
    if(opd.optype==OPvar){
        int idx=symbolset.sets[opd.data.symbolads].infor.var.localid;
        localsymbolads[idx]=opd.data.symbolads;
        if(!ifkilled(varkill,vregsize+idx))addinvector(vec,vregsize+idx);
    }
}

void ssa_addlocalvar(IRoperand opd,int vregsize,Vector *vec,int *localsymbolads){
    if(opd.optype==OPvar){
        int idx=symbolset.sets[opd.data.symbolads].infor.var.localid;
        localsymbolads[idx]=opd.data.symbolads;
        addinvector(vec,vregsize+idx);
    }
}

void ssa_ue_kill(Bblock curblock,Vector *curue,Vector *curkill,int vregsize,int *localsymbolads){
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
            case IRload:
            if(code.opd1.optype==OPvar){
                if(iflocalvar_notargarray(code.opd1))ssa_addlocalvar_ue(code.opd1,vregsize,curue,curkill,localsymbolads);
            }
            else if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
            addkill(code.rst,curkill);
            break;
            case IRstore:
            addue(code.rst,curkill,curue);
            if(code.opd1.optype==OPvar){
                if(iflocalvar_notargarray(code.opd1))ssa_addlocalvar(code.opd1,vregsize,curkill,localsymbolads);
            }
            else if(code.opd1.optype==OPreg)addkill(code.opd1,curkill);
            break;
            case IRads:
            if(code.opd1.optype==OPvar){
                if(iflocalvar_notargarray(code.opd1))ssa_addlocalvar_ue(code.opd1,vregsize,curue,curkill,localsymbolads);
            }
            else if(code.opd1.optype==OPreg)addue(code.opd1,curkill,curue);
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

int ifinvector(Vector *temp,int reg){
    int index=reg>>5;
    return temp->vector[index]>>(reg&31)&1u;
}

void phi_analysis(CFG *cfg,int blockid,int varid,int vregsize,int *localsymbolads){
    Bblock curblock=cfg->bblock[blockid];
    Phiset *curphiset=&(cfg->bblock[blockid].phiset);
    curphiset->phinum++;
    curphiset->phicode=realloc(curphiset->phicode,sizeof(phi)*(curphiset->phinum));
    if(varid>=vregsize){
        curphiset->phicode[curphiset->phinum-1].phiid.optype=OPvar;
        curphiset->phicode[curphiset->phinum-1].phiid.data.symbolads=localsymbolads[varid-vregsize];
        curphiset->phicode[curphiset->phinum-1].argset=(IRoperand*)malloc((curblock.frontnum)*sizeof(IRoperand));
        for(int i=0;i<curblock.frontnum;i++){
            curphiset->phicode[curphiset->phinum-1].argset[i].optype=OPvar;
            curphiset->phicode[curphiset->phinum-1].argset[i].data.symbolads=localsymbolads[varid-vregsize];
            curphiset->phicode[curphiset->phinum-1].argset[i].version=-1;
        }
    }
    else{
        curphiset->phicode[curphiset->phinum-1].phiid.optype=OPreg;
        curphiset->phicode[curphiset->phinum-1].phiid.regid=varid;
        curphiset->phicode[curphiset->phinum-1].argset=(IRoperand*)malloc((curblock.frontnum)*sizeof(IRoperand));
        for(int i=0;i<curblock.frontnum;i++){
            curphiset->phicode[curphiset->phinum-1].argset[i].optype=OPreg;
            curphiset->phicode[curphiset->phinum-1].argset[i].regid=varid;
            curphiset->phicode[curphiset->phinum-1].argset[i].version=-1;
        }
    }
}

void semi_pruned_SSA(CFG *cfg,int vregsize,int localidx,Marginal marginal){//此时的计算，我们仍保留删除掉的变量,因为删除掉的一定是死掉的(未参与分析)
    Vector **liveout=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
    Vector **UEvar=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
    Vector **Varkill=(Vector**)malloc(sizeof(Vector*)*(cfg->blocknum));
    int *localsymbolads=(int*)calloc(localidx,sizeof(int));
    for(int i=0;i<cfg->blocknum;i++){
        cfg->bblock[i].phiset.phinum=0;
        cfg->bblock[i].phiset.phicode=NULL;
        liveout[i]=Initvector(vregsize+localidx);
        UEvar[i]=Initvector(vregsize+localidx);
        Varkill[i]=Initvector(vregsize+localidx);
    }//initializing set
    for(int i=0;i<cfg->blocknum;i++){
        Bblock curblock=cfg->bblock[i];
        ssa_ue_kill(curblock,UEvar[i],Varkill[i],vregsize,localsymbolads);
    }
    int *order=(int*)calloc(cfg->blocknum,sizeof(int));
    int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
    int index=0;
    dfs(0,visited,cfg,order,&index);
    free(visited);
    int endflag=1;
    Vector *tempinter=Initvector(vregsize+localidx);
    Vector *templive=Initvector(vregsize+localidx);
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
    }//此时liveout以固定，可以开始phi工作,目标是构建每个block的phiset
    int *worklist=(int*)calloc(cfg->blocknum,sizeof(int));
    int worknum=0;
    for(int i=0;i<vregsize+localidx;i++){//逐变量分析
        int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
        for(int j=0;j<cfg->blocknum;j++){
            if(!ifinvector(Varkill[j],i))continue;
            if(ifinvector(liveout[j],i) || ifinvector(UEvar[j],i)){//使用过，或者后续传播要用
                worklist[worknum++]=j;
            }
        }
        while(worknum){
            int workblock=worklist[--worknum];
            for(int k=0;k<marginal.msize[workblock];k++){
                int dommarginal=marginal.mset[workblock][k];
                if(visited[dommarginal])continue;
                if(ifinvector(liveout[dommarginal],i) || ifinvector(UEvar[dommarginal],i)){
                    phi_analysis(cfg,dommarginal,i,vregsize,localsymbolads);
                    visited[dommarginal]=1;
                    worklist[worknum++]=dommarginal;//传播
                }
            }
        }
        free(visited);
    }
    free(localsymbolads);
    free(worklist);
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
        free(liveout[i]->vector);
        free(liveout[i]);
    }
    free(liveout);
    free(UEvar);
    free(Varkill);
}