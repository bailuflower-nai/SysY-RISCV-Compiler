#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Symbolset symbolset;
extern Tacset tacset;
extern Label label;
extern int **all_version_statistics;

typedef struct Invariant{
    Tac *invarianttac;
    int *before;
    int *after;
    int *codenum;
    int tacnum;
    int volume;
}Invariant;
Invariant invariant;
int *invarianttacads;//需要一个数组记录那些多次移动的指令

typedef struct Bucket{
    int **bucket;
    int *pernum;
}Bucket;

extern Bucket **alldomtree;//这是必要的，还是保存了好

typedef struct dominfo{
    int *domin;
    int *domout;
}dominfo;

dominfo curdominfo;

typedef struct Backedge{
    int *beginnode;//循环头
    int *endnode;//回边
    int edgenum;
    int volume;
}Backedge;

Backedge backedge;

typedef struct Loopbody{
    int loophead;
    int *loopbody;
    int bodyvolume;
    int bodynum;
    int *loopend;
    int endnum;
    int endvolume;
}Loopbody;

typedef struct Loopset{
    Loopbody *loops;
    int loopnum;
    int loopvolume;
    int *looporder;
}Loopset;

Loopset loopset;

bool **invariantvar;//第二坐标是version
bool **invariantarray;

// char* printirtypes(IRop irop){
//     switch(irop){
//         case IRadd:return "add";
//         case IRmul:return "mul";
//         case IRdiv:return "div";
//         case IRsub:return "sub";
//         case IRmod:return "mod";
//         case IRload:return "load";
//         case IRstore:return "store";
//         case IRads:return "addr";
//         case IRequal:return "if equal";
//         case IRnequal:return "if notequal";
//         case IRless:return "if less than";
//         case IRmore:return "if more than";
//         case IRlequal:return "if less equal";
//         case IRmequal:return "if more equal";
//         case IRmov:return "mov";
//         case IRgoto:return "goto";
//         case IRbr:return "br";
//         case IRcall:return "funcall";
//         case IRreturn:return "return";
//         case IRarg:return "set args";
//         case IRparam:return "paramlist";
//         default:return "";
//     }
// }

// void printiropds(IRoperand temp) {
//     char buf[20];
//     switch (temp.optype) {
//         case OPnull:snprintf(buf, sizeof(buf), "null");break;
//         case OPconstint:snprintf(buf, sizeof(buf), "%d", temp.data.constint);break;
//         case OPconstfloat:snprintf(buf, sizeof(buf), "%.2f", temp.data.constfloat);break;
//         case OPlabel:snprintf(buf, sizeof(buf), "label:%d", temp.data.labelads);break;
//         case OPreg:snprintf(buf, sizeof(buf), "reg:%%%d.v%d", temp.regid,temp.version);break;
//         case OPvar:snprintf(buf, sizeof(buf), "%s.v%d", symbolset.sets[temp.data.symbolads].symname,temp.version);break;
//         default:snprintf(buf, sizeof(buf), "false");
//     }
//     printf("%-15s", buf);
// }

Tac *licm_tac;
bool *sign_everytac;
int licm_tacnum=0;
typedef struct Taccode{
    Tac curcode;
    int codeads;
}Taccode;

typedef struct licm_everyblock{
    Taccode **licm_everyblock;
    int *licm_everyblock_pernum;
}licm_everyblock;

licm_everyblock everyblock;

bool ifglobalvar(IRoperand opd){
    if(opd.optype==OPvar){
        int symbolads=opd.data.symbolads;
        return symbolset.sets[symbolads].infor.var.ifglobal;
    }
    return false;
}

void init_invariant(){
    invariant.volume=20;
    invariant.tacnum=0;
    invariant.after=(int*)malloc(sizeof(int)*(invariant.volume));
    invariant.before=(int*)malloc(sizeof(int)*(invariant.volume));
    invariant.invarianttac=(Tac*)malloc(sizeof(Tac)*(invariant.volume));
    invariant.codenum=(int*)malloc(sizeof(int)*(invariant.volume));
}

void licm_dfsinfo(int *index,int *visited,int curblock,int curdomtree){
    if(visited[curblock])return;
    visited[curblock]=1;
    curdominfo.domin[curblock]=(*index)++;
    for(int i=0;i<alldomtree[curdomtree]->pernum[curblock];i++){
        int next=alldomtree[curdomtree]->bucket[curblock][i];
        licm_dfsinfo(index,visited,next,curdomtree);
    }
    curdominfo.domout[curblock]=(*index)++;
}

int ifadomb(dominfo curdominfo,int blocka,int blockb){
    if(curdominfo.domin[blocka]<=curdominfo.domin[blockb] && curdominfo.domout[blocka]>=curdominfo.domout[blockb])return 1;
    return 0;
}

void backedgeinfo(CFG *cfg){
    for(int i=0;i<cfg->blocknum;i++){
        Bblock curblock=cfg->bblock[i];
        for(int j=0;j<curblock.backnum;j++){
            int backid=curblock.back[j];
            if(ifadomb(curdominfo,backid,i)){
                if(backedge.edgenum>=backedge.volume){
                    backedge.volume*=2;
                    backedge.beginnode=realloc(backedge.beginnode,sizeof(int)*backedge.volume);
                    backedge.endnode=realloc(backedge.endnode,sizeof(int)*backedge.volume);
                }
                backedge.beginnode[backedge.edgenum]=backid;
                backedge.endnode[backedge.edgenum]=i;
                backedge.edgenum++;
            }
        }
    }
}

void loopinfo(CFG *cfg){
    int *stack=(int*)malloc(sizeof(int)*(cfg->blocknum));
    int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
    for(int i=0;i<backedge.edgenum;i++){
        int *inloop=(int*)calloc(cfg->blocknum,sizeof(int));
        int last=0;
        int begin=backedge.beginnode[i],end=backedge.endnode[i];
        if(!visited[begin]){
            visited[begin]=1;
            if(loopset.loopnum>=loopset.loopvolume){
                loopset.loopvolume*=2;
                loopset.loops=realloc(loopset.loops,sizeof(Loopbody)*loopset.loopvolume);
                //loopset.looporder=realloc(loopset.looporder,sizeof(int)*loopset.loopvolume);
                int *inloop=(int*)calloc(cfg->blocknum,sizeof(int));
                for(int j=loopset.loopvolume/2;j<loopset.loopvolume;j++){
                    loopset.loops[j].loopbody=(int*)malloc(sizeof(int)*(cfg->blocknum));
                    loopset.loops[j].bodyvolume=cfg->blocknum;
                    loopset.loops[j].loopend=(int*)malloc(sizeof(int)*(cfg->blocknum));
                    loopset.loops[j].endvolume=cfg->blocknum;
                    loopset.loops[j].bodynum=0;
                    loopset.loops[j].endnum=0;
                }
            }
            loopset.loops[loopset.loopnum].loophead=begin;
            loopset.loops[loopset.loopnum].loopend[loopset.loops[loopset.loopnum].endnum++]=end;
            for(int j=0;j<cfg->bblock[end].frontnum;j++){
                stack[last++]=cfg->bblock[end].front[j];
            }                   
            while(last){
                int curblockid=stack[--last];
                if(curblockid==begin)continue;
                if(inloop[curblockid])continue;
                inloop[curblockid]=1;
                loopset.loops[loopset.loopnum].loopbody[loopset.loops[loopset.loopnum].bodynum++]=curblockid;
                for(int j=0;j<cfg->bblock[curblockid].frontnum;j++)stack[last++]=cfg->bblock[curblockid].front[j];
            }
            free(inloop);
            loopset.loopnum++;
        }
        else{
            for(int j=0;j<loopset.loopnum;j++){
                if(loopset.loops[j].loophead==begin){
                    loopset.loops[j].loopend[loopset.loops[j].endnum++]=end;
                    int *inloop=(int*)calloc(cfg->blocknum,sizeof(int));
                    for(int k=0;k<loopset.loops[j].bodynum;k++)inloop[loopset.loops[j].loopbody[k]]=1;//标记已有的
                    for(int k=0;k<cfg->bblock[end].frontnum;k++){
                        stack[last++]=cfg->bblock[end].front[k];
                    }
                    while(last){
                        int curblockid=stack[--last];
                        if(curblockid==begin)continue;
                        if(inloop[curblockid])continue;
                        inloop[curblockid]=1;
                        loopset.loops[j].loopbody[loopset.loops[j].bodynum++]=curblockid;
                        for(int k=0;k<cfg->bblock[curblockid].frontnum;k++)stack[last++]=cfg->bblock[curblockid].front[k];
                    }
                    free(inloop);
                    break;
                }
            }
        }
        //free(inloop);//好像挺容易爆炸的，还是做个保险，但是如果有多出口，这个body还是可能不干净
    }
    free(visited);
    free(stack);
}

void orderloop(){
    loopset.looporder=(int*)malloc(sizeof(int)*(loopset.loopnum));
    for(int i=0;i<loopset.loopnum;i++){
        loopset.looporder[i]=i;//简单冒泡即可，我们需要由内向外分析
    }
    for(int i=0;i<loopset.loopnum-1;i++){
        int orderflag=0;
        for(int j=0;j<loopset.loopnum-i-1;j++){
            int loopjhead=loopset.loops[loopset.looporder[j]].loophead;
            int loopjto1head=loopset.loops[loopset.looporder[j+1]].loophead;
            if(ifadomb(curdominfo,loopjhead,loopjto1head)){
                int temp=loopset.looporder[j];
                loopset.looporder[j]=loopset.looporder[j+1];
                loopset.looporder[j+1]=temp;
                orderflag=1;
            }
        }
        if(orderflag==0)break;
    }
}

void signinvariantvar(CFG *cfg,int curloop){//数组不参与分析，后续会专门分析数组,现在专心分析reg
    bool *loopblock=(bool*)calloc(cfg->blocknum,sizeof(bool));
    loopblock[loopset.loops[curloop].loophead]=true;
    for(int i=0;i<loopset.loops[curloop].bodynum;i++)loopblock[loopset.loops[curloop].loopbody[i]]=true;
    for(int i=0;i<loopset.loops[curloop].endnum;i++)loopblock[loopset.loops[curloop].loopend[i]]=true;
    for(int i=0;i<cfg->blocknum;i++){
        if(loopblock[i])continue;
        Bblock *curblock=&(cfg->bblock[i]);
        Phiset *curphiset=&(curblock->phiset);
        for(int j=0;j<curphiset->phinum;j++){
            phi *curphi=&(curphiset->phicode[j]);
            invariantvar[curphi->phiid.regid][curphi->phiid.version]=true;
        }
        for(int j=curblock->startcode;j<=curblock->endcode;j++){
            Tac *curtac=&(tacset.taccode[j]);
            switch(curtac->irop){
                case IRadd:case IRmul:case IRsub:case IRdiv:case IRmod:case IRequal:case IRnequal:case IRmore:case IRless:
                case IRmequal:case IRlequal:invariantvar[curtac->rst.regid][curtac->rst.version]=true;break;
                case IRload:invariantvar[curtac->rst.regid][curtac->rst.version]=true;break;
                case IRparam:invariantvar[curtac->rst.regid][curtac->rst.version]=true;break;
                case IRads:invariantvar[curtac->rst.regid][curtac->rst.version]=true;break;
                case IRmov:invariantvar[curtac->rst.regid][curtac->rst.version]=true;break;
                case IRcall:invariantvar[curtac->rst.regid][curtac->rst.version]=true;break;
                case IRstore:if(curtac->opd1.optype==OPreg)invariantvar[curtac->opd1.regid][curtac->opd1.version]=true;
                else if(curtac->opd1.optype==OPvar){//这种情况其实不存在,局部变量都被reg化了
                    if(!ifglobalvar(curtac->opd1) && !symbolset.sets[curtac->opd1.data.symbolads].type.ndim){
                        int tempidx=symbolset.sets[curtac->opd1.data.symbolads].infor.var.localid;
                        invariantarray[tempidx][curtac->opd1.version]=true;//这里可能会有问题，注意
                    }
                }
                break;
                default:break;
            }
        }
    }
    free(loopblock);
}

void addin_invarianttac(int curtacid,int curblock,CFG *cfg,int curloop){
    if(invariant.tacnum>=invariant.volume){
        invariant.volume*=2;
        invariant.invarianttac=realloc(invariant.invarianttac,sizeof(Tac)*(invariant.volume));
        invariant.after=realloc(invariant.after,sizeof(int)*(invariant.volume));
        invariant.before=realloc(invariant.before,sizeof(int)*(invariant.volume));
        invariant.codenum=realloc(invariant.codenum,sizeof(int)*(invariant.volume));
    }
    int headblock=loopset.loops[curloop].loophead;
    int domblock=0;
    for(int i=0;i<cfg->bblock[headblock].frontnum;i++){//
        int frontblock=cfg->bblock[headblock].front[i];
        if(ifadomb(curdominfo,frontblock,headblock)){
            domblock=frontblock;
            break;
        }
    }
    if(invarianttacads[curtacid]>-1){//多次改变的指令
        invariant.after[invarianttacads[curtacid]]=domblock;
    }
    else{
        invarianttacads[curtacid]=invariant.tacnum;//记录指令位置
        invariant.codenum[invariant.tacnum]=curtacid;
        invariant.invarianttac[invariant.tacnum]=tacset.taccode[curtacid];
        invariant.before[invariant.tacnum]=curblock;
        invariant.after[invariant.tacnum]=domblock;
        invariant.tacnum++;
    }
}

void signinvarianttac(CFG *cfg,int curloop){
    int endflag=1;
    bool *ifsigned=(bool*)calloc(tacset.codenum,sizeof(bool));
    bool **ifsigned_phi=(bool**)malloc(sizeof(bool*)*(cfg->blocknum));
    for(int i=0;i<cfg->blocknum;i++)ifsigned_phi[i]=(bool*)calloc(cfg->bblock[i].phiset.phinum,sizeof(bool));
    int *analysisblock=(int*)malloc(sizeof(int)*(1+loopset.loops[curloop].bodynum+loopset.loops[curloop].endnum));
    int index=0;
    analysisblock[index++]=loopset.loops[curloop].loophead;
    for(int i=0;i<loopset.loops[curloop].bodynum;i++){
        analysisblock[index++]=loopset.loops[curloop].loopbody[i];
    }
    for(int i=0;i<loopset.loops[curloop].endnum;i++){
        analysisblock[index++]=loopset.loops[curloop].loopend[i];
    }

    bool temp_ifpure=true;

    for(int blockidx=0;blockidx<index;blockidx++){
        Bblock *curblock=&(cfg->bblock[analysisblock[blockidx]]);
        for(int i=curblock->startcode;i<=curblock->endcode;i++){
            Tac *curtac=&(tacset.taccode[i]);
            if(curtac->irop==IRstore){
                temp_ifpure=false;
                break;
            }
            if(curtac->irop==IRcall){
                temp_ifpure=false;
                break;
            }
        }
    }

    while(endflag){
        endflag=0;
        for(int blockidx=0;blockidx<index;blockidx++){
            Bblock *curblock=&(cfg->bblock[analysisblock[blockidx]]);
            Phiset *curphiset=&(curblock->phiset);
            for(int i=0;i<curphiset->phinum;i++){
                if(ifsigned_phi[analysisblock[blockidx]][i])continue;
                phi *curphi=&(curphiset->phicode[i]);
                if(curphi->argset){
                    int changeflag=1;
                    for(int j=0;j<curblock->frontnum;j++){
                        if(curphi->argset[j].optype==OPconstfloat || curphi->argset[j].optype==OPconstint)continue;
                        if(curphi->argset[j].optype==OPreg && invariantvar[curphi->argset[j].regid][curphi->argset[j].version])continue;
                        changeflag=0;
                        break;
                    }
                    if(changeflag){
                        endflag=1;
                        ifsigned_phi[analysisblock[blockidx]][i]=true;
                        invariantvar[curphi->phiid.regid][curphi->phiid.version]=true;
                    }
                }
            }
            for(int i=curblock->startcode;i<=curblock->endcode;i++){
                if(ifsigned[i])continue;
                Tac *curtac=&(tacset.taccode[i]);
                switch(curtac->irop){
                    case IRadd:case IRmul:case IRsub:case IRdiv:case IRmod:case IRequal:case IRnequal:case IRmore:case IRless:
                    case IRmequal:case IRlequal:
                    if(curtac->opd1.optype==OPreg && curtac->opd2.optype==OPreg){
                        if(invariantvar[curtac->opd1.regid][curtac->opd1.version] && invariantvar[curtac->opd2.regid][curtac->opd2.version]){
                            endflag=1;
                            invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                            ifsigned[i]=true;
                            addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                        }
                    }
                    else if(curtac->opd1.optype==OPreg){
                        if(invariantvar[curtac->opd1.regid][curtac->opd1.version]){
                            endflag=1;
                            invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                            ifsigned[i]=true;
                            addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                        }
                    }
                    else if(curtac->opd2.optype==OPreg){
                        if(invariantvar[curtac->opd2.regid][curtac->opd2.version]){
                            endflag=1;
                            invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                            ifsigned[i]=true;
                            addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                        }
                    }
                    break;
                    case IRmov:
                    if(curtac->opd1.optype==OPreg){
                        if(invariantvar[curtac->opd1.regid][curtac->opd1.version]){
                            endflag=1;
                            invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                            ifsigned[i]=true;
                            addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                        }
                    }
                    else if(curtac->opd1.optype==OPconstint || curtac->opd1.optype==OPconstfloat){
                        endflag=1;
                        invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                        ifsigned[i]=true;
                        addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                    }
                    break;
                    case IRload://事实上,现在仍旧有两种load，一种是加载基地址，第二种是加载数组元素与全局变量,加载基地址用在参数数组
                    if(curtac->opd1.optype==OPvar){
                        if(!ifglobalvar(curtac->opd1) && symbolset.sets[curtac->opd1.data.symbolads].infor.var.isparam){//参数数组,这是在加载地址，实际上也可以提出
                            endflag=1;
                            invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                            ifsigned[i]=true;
                            addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                        }
                        else if(ifglobalvar(curtac->opd1) && symbolset.sets[curtac->opd1.data.symbolads].type.ndim){//全局变量,包括数组基地址
                            endflag=1;
                            invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                            ifsigned[i]=true;
                            addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                        }
                    }
                    // else if(curtac->opd1.optype==OPreg){//加载元素，用reg
                    //     if(invariantvar[curtac->opd1.regid][curtac->opd1.version]){
                    //         endflag=1;
                    //         invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                    //         ifsigned[i]=true;
                    //         addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                    //     }
                    // }
                    break;
                    case IRads:
                    if(curtac->opd1.optype==OPreg){//这部分用于参数数组
                        if((invariantvar[curtac->opd1.regid][curtac->opd1.version] && curtac->opd2.optype==OPconstint)){
                            endflag=1;
                            invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                            ifsigned[i]=true;
                            addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                        }
                        else if((invariantvar[curtac->opd1.regid][curtac->opd1.version] && invariantvar[curtac->opd2.regid][curtac->opd2.version])){
                            endflag=1;
                            invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                            ifsigned[i]=true;
                            addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                        }
                    }
                    else if(curtac->opd1.optype==OPvar){//局部数组和全局数组都这样做
                        if(!ifglobalvar(curtac->opd1)){//局部数组的基地址是不会变的
                            if((curtac->opd2.optype==OPreg && invariantvar[curtac->opd2.regid][curtac->opd2.version])
                            ||curtac->opd2.optype==OPconstint || curtac->opd2.optype==OPconstfloat){
                                endflag=1;
                                invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                                ifsigned[i]=true;
                                addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                            }
                        }
                        else{
                            if(curtac->opd2.optype==OPconstint || invariantvar[curtac->opd2.regid][curtac->opd2.version]){
                                endflag=1;
                                invariantvar[curtac->rst.regid][curtac->rst.version]=true;
                                ifsigned[i]=true;
                                addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                            }
                        }
                    }
                    break;
                    case IRstore:
                    // if(curtac->opd1.optype==OPreg){
                    //     if(invariantvar[curtac->opd1.regid][curtac->opd1.version]){
                    //         if(curtac->rst.optype==OPconstfloat || curtac->rst.optype==OPconstint){
                    //             endflag=1;
                    //             ifsigned[i]=true;
                    //             addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                    //         }
                    //         else if(invariantvar[curtac->rst.regid][curtac->rst.version]){
                    //             endflag=1;
                    //             ifsigned[i]=true;
                    //             addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                    //         }
                    //     }
                    // }
                    // else if(curtac->opd1.optype==OPvar){
                    //     if(ifglobalvar(curtac->opd1) && !symbolset.sets[curtac->opd1.data.symbolads].type.ndim){
                    //         if(curtac->rst.optype==OPconstfloat || curtac->rst.optype==OPconstint || invariantvar[curtac->rst.regid][curtac->rst.version]){
                    //             endflag=1;
                    //             ifsigned[i]=true;
                    //             addin_invarianttac(i,analysisblock[blockidx],cfg,curloop);
                    //         }
                    //     }
                    // }
                    break;
                    default:break;
                }
            }
        }
    }
    free(ifsigned);
    for(int i=0;i<cfg->blocknum;i++)free(ifsigned_phi[i]);
    free(ifsigned_phi);
    free(analysisblock);
}

int licm_cmp_inc(const void *a,const void *b){
    const Taccode taccodea=*(const Taccode*)a;
    const Taccode taccodeb=*(const Taccode*)b;
    return taccodea.codeads-taccodeb.codeads;
}

void SORT_licmtac(CFG *cfg){
    everyblock.licm_everyblock=(Taccode**)malloc(sizeof(Taccode*)*(cfg->blocknum));
    everyblock.licm_everyblock_pernum=(int*)calloc(cfg->blocknum,sizeof(int));
    for(int i=0;i<cfg->blocknum;i++){
        everyblock.licm_everyblock[i]=(Taccode*)malloc(sizeof(Taccode)*(invariant.tacnum));
    }
    for(int i=0;i<invariant.tacnum;i++){
        sign_everytac[invariant.codenum[i]]=true;//标记这条指令为不变量
        int afterblock=invariant.after[i];
        everyblock.licm_everyblock[afterblock][everyblock.licm_everyblock_pernum[afterblock]].codeads=invariant.codenum[i];
        everyblock.licm_everyblock[afterblock][everyblock.licm_everyblock_pernum[afterblock]++].curcode=invariant.invarianttac[i];
    }
    for(int i=0;i<cfg->blocknum;i++){
        qsort(everyblock.licm_everyblock[i],everyblock.licm_everyblock_pernum[i],sizeof(Taccode),licm_cmp_inc);
    }
}

void LICM_function(CFG *cfg){//startcode和endcode最后再更新，因为分析还需要
    int *newstartcode=(int*)malloc(sizeof(int)*(cfg->blocknum));
    int *newendcode=(int*)malloc(sizeof(int)*(cfg->blocknum));
    for(int i=0;i<cfg->blocknum;i++){
        Bblock *curblock=&(cfg->bblock[i]);
        newstartcode[i]=licm_tacnum;
        int gotobrcode=-1;
        for(int j=curblock->endcode;j>=curblock->startcode;j--){
            if(sign_everytac[j])continue;
            if(tacset.taccode[j].irop==IRreturn || tacset.taccode[j].irop==IRgoto || tacset.taccode[j].irop==IRbr){
                gotobrcode=j;
                break;
            }
        }
        for(int j=curblock->startcode;j<=curblock->endcode;j++){
            if(sign_everytac[j])continue;
            if(j==gotobrcode)continue;
            licm_tac[licm_tacnum++]=tacset.taccode[j];
        }
        for(int j=0;j<everyblock.licm_everyblock_pernum[i];j++){
            licm_tac[licm_tacnum++]=everyblock.licm_everyblock[i][j].curcode;
        }
        if(gotobrcode!=-1)licm_tac[licm_tacnum++]=tacset.taccode[gotobrcode];
        newendcode[i]=licm_tacnum-1;
    }
    for(int i=0;i<cfg->blocknum;i++){
        label.labelset[cfg->bblock[i].blocklabel]=newstartcode[i];
        cfg->bblock[i].startcode=newstartcode[i];
        cfg->bblock[i].endcode=newendcode[i];
    }
    free(newendcode);
    free(newstartcode);
}

void licm_init(CFG *cfg,int cfgid,int vregsize,int localidx){
    init_invariant();
    invarianttacads=(int*)calloc(tacset.codenum,sizeof(int));
    memset(invarianttacads,-1,sizeof(int)*tacset.codenum);

    curdominfo.domin=(int*)calloc(cfg->blocknum,sizeof(int));
    curdominfo.domout=(int*)calloc(cfg->blocknum,sizeof(int));
    int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
    int index=0;
    licm_dfsinfo(&index,visited,0,cfgid);//支配判断需要，先进后出原则
    free(visited);

    backedge.volume=30;
    backedge.beginnode=(int*)malloc(sizeof(int)*30);
    backedge.endnode=(int*)malloc(sizeof(int)*30);
    backedge.edgenum=0;
    backedgeinfo(cfg);//回边构造
}

void licm_free(CFG *cfg){
    free(curdominfo.domin);
    free(curdominfo.domout);
    free(backedge.beginnode);
    free(backedge.endnode);
    // for(int j=0;j<loopset.loopvolume;j++){
    //     free(loopset.loops[j].loopbody);
    //     free(loopset.loops[j].loopend);
    // }
    // free(loopset.loops);
    // free(loopset.looporder);
    for(int j=0;j<cfg->blocknum;j++)free(everyblock.licm_everyblock[j]);
    free(everyblock.licm_everyblock);
    free(everyblock.licm_everyblock_pernum);
    free(invariant.invarianttac);
    free(invariant.before);
    free(invariant.after);
    free(invariant.codenum);
    free(invarianttacads);
}

void LICM(){//计划是先找出所有要改变位置的tac，然后再统一修改
    licm_tac=(Tac*)malloc(sizeof(Tac)*(tacset.codenum));
    sign_everytac=(bool*)calloc(tacset.codenum,sizeof(bool));

    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
        int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;

        licm_init(cfg,i,vregsize,localidx);

        loopset.loopnum=0;
        loopset.loopvolume=30;
        loopset.loops=(Loopbody*)malloc(sizeof(Loopbody)*30);
        for(int j=0;j<30;j++){
            loopset.loops[j].loopbody=(int*)malloc(sizeof(int)*(cfg->blocknum));
            loopset.loops[j].bodyvolume=cfg->blocknum;
            loopset.loops[j].loopend=(int*)malloc(sizeof(int)*(cfg->blocknum));
            loopset.loops[j].endvolume=cfg->blocknum;
            loopset.loops[j].bodynum=0;
            loopset.loops[j].endnum=0;
        }
        
        loopinfo(cfg);
        orderloop();//得到了支配关系主导的循环分析顺序
        // for(int j=0;j<loopset.loopnum;j++){
        //     printf("head:%d",loopset.loops[j].loophead);
        //     for(int k=0;k<loopset.loops[j].endnum;k++)printf("end:%d",loopset.loops[j].loopend[k]);
        //     for(int k=0;k<loopset.loops[j].bodynum;k++)printf("body:%d",loopset.loops[j].loopbody[k]);
        //     printf("\n");
        // }
        for(int j=0;j<loopset.loopnum;j++){
            invariantvar=(bool**)malloc(sizeof(bool*)*(vregsize+localidx));//这个集合是loopset每个循环独有的
            for(int k=0;k<vregsize+localidx;k++){
                invariantvar[k]=(bool*)calloc(all_version_statistics[i][k],sizeof(bool));
            }
            invariantarray=(bool**)malloc(sizeof(bool*)*localidx);
            for(int k=0;k<localidx;k++){
                invariantarray[k]=(bool*)calloc(all_version_statistics[i][k],sizeof(bool));
            }
            int curloop=loopset.looporder[j];
            signinvariantvar(cfg,curloop);
            signinvarianttac(cfg,curloop);
            for(int k=0;k<vregsize+localidx;k++)free(invariantvar[k]);
            free(invariantvar);
            for(int k=0;k<localidx;k++)free(invariantarray[k]);
            free(invariantarray);
        }//得到了每个cfg主导的invariant，因为code总数不变，所以可以开始重构tacset
//采用这样的方式，用一个bool数组判断tacset所有指令是否产生移动(首先，需要收集各个block新增的指令，然后在这个过程中可以标记)
//然后，如果block的指令不产生移动，就顺着复制下去，如果移动就跳过，处理完本block的所有指令，再加上新增指令即可
        SORT_licmtac(cfg);
        LICM_function(cfg);
        // printf("changecodenum:%d\n",invariant.tacnum);
        // for(int j=0;j<invariant.tacnum;j++){
        //     printf("%s   ",printirtypes(invariant.invarianttac[j].irop));
        //     printiropds(invariant.invarianttac[j].opd1);
        //     printiropds(invariant.invarianttac[j].opd2);
        //     printiropds(invariant.invarianttac[j].rst);
        //     printf("   beforeblock:%d   afterblock:%d",invariant.before[j],invariant.after[j]);
        //     printf("\n");
        // }

        licm_free(cfg);
    }

    Tac *temp=tacset.taccode;
    tacset.taccode=licm_tac;
    tacset.codenum=licm_tacnum;
    licm_tacnum=0;
    free(temp);
    free(sign_everytac);
    for(int i=0;i<tacset.codenum;i++){
        if(tacset.taccode[i].irop==IRlabel){
            int cur=tacset.taccode[i].opd1.data.labelads;
            label.labelset[cur]=i;
        }
    }
}