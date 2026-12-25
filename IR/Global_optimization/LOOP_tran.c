#include "Basic_datastructure.h"
#include "IR/SEMANTIC/Sem_action.h"

extern Roughbb roughbb;
extern Tacset tacset;
extern Symbolset symbolset;
extern Label label;

extern int* lengauer_tarjan(CFG *cfg);

typedef struct Bucket{
    int **bucket;
    int *pernum;
}Bucket;

static Bucket *curdomtree;

typedef struct dominfo{
    int *domin;
    int *domout;
}dominfo;

static dominfo curdominfo;

typedef struct Backedge{
    int *beginnode;//循环头
    int *endnode;//回边
    int edgenum;
    int volume;
}Backedge;

static Backedge backedge;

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

static Loopset loopset;

static void looptran_dfsinfo(int *index,int *visited,int curblock){
    if(visited[curblock])return;
    visited[curblock]=1;
    curdominfo.domin[curblock]=(*index)++;
    for(int i=0;i<curdomtree->pernum[curblock];i++){
        int next=curdomtree->bucket[curblock][i];
        looptran_dfsinfo(index,visited,next);
    }
    curdominfo.domout[curblock]=(*index)++;
}

static int ifadomb(int blocka,int blockb){
    if(curdominfo.domin[blocka]<=curdominfo.domin[blockb] && curdominfo.domout[blocka]>=curdominfo.domout[blockb])return 1;
    return 0;
}

static void backedgeinfo(CFG *cfg){
    for(int i=0;i<cfg->blocknum;i++){
        Bblock curblock=cfg->bblock[i];
        for(int j=0;j<curblock.backnum;j++){
            int backid=curblock.back[j];
            if(ifadomb(backid,i)){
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

static void loopinfo(CFG *cfg){
    int *stack=(int*)malloc(sizeof(int)*(cfg->blocknum));
    int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
    for(int i=0;i<backedge.edgenum;i++){
        int last=0;
        int begin=backedge.beginnode[i],end=backedge.endnode[i];
        if(!visited[begin]){
            visited[begin]=1;
            int *inloop=(int*)calloc(cfg->blocknum,sizeof(int));
            if(loopset.loopnum>=loopset.loopvolume){
                loopset.loopvolume*=2;
                loopset.loops=realloc(loopset.loops,sizeof(Loopbody)*loopset.loopvolume);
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
    }
    free(visited);
    free(stack);
}

static void orderloop(){
    loopset.looporder=(int*)malloc(sizeof(int)*(loopset.loopnum));
    for(int i=0;i<loopset.loopnum;i++){
        loopset.looporder[i]=i;//简单冒泡即可，我们需要由内向外分析
    }
    for(int i=0;i<loopset.loopnum-1;i++){
        int orderflag=0;
        for(int j=0;j<loopset.loopnum-i-1;j++){
            int loopjhead=loopset.loops[loopset.looporder[j]].loophead;
            int loopjto1head=loopset.loops[loopset.looporder[j+1]].loophead;
            if(ifadomb(loopjhead,loopjto1head)){
                int temp=loopset.looporder[j];
                loopset.looporder[j]=loopset.looporder[j+1];
                loopset.looporder[j+1]=temp;
                orderflag=1;
            }
        }
        if(orderflag==0)break;
    }
}

static Bucket* init_domtree(int size){
    Bucket *temp=(Bucket*)malloc(sizeof(Bucket));
    temp->bucket=(int**)malloc(sizeof(int*)*size);
    temp->pernum=(int*)calloc(size,sizeof(int));
    for(int i=0;i<size;i++)temp->bucket[i]=(int*)malloc(sizeof(int)*size);
    return temp;
}

typedef struct loopvar{
    IRoperand loopreg;
    IRoperand loopbegin;
    IRoperand loopend;
    int step;
}loopvar;

typedef enum row_col{
    row,col,none
}row_col;

typedef struct Addrvar{
    IRoperand addr1;//第一维度，仅判定二维数组，并且addr模式为mul后add后addr，这样就是二维数组
    IRoperand addr2;//第二维度，乘4的是第二维度
    row_col type;//row表示友好,col表示不友好
}Addrvar;

typedef struct pattern_a{//以经典i-j-k为说明
    loopvar loopin;
    loopvar loopmid;
    loopvar loopout;
    IRoperand reduction;
    bool ifstore_in_mid;//计算是否被写回某个store,且这个store是ij
    bool load_row;//是否有一个缓存友好
    bool load_col;//是否有一个缓存不友好
    Addrvar loadrow;
    Addrvar loadcol;
    Addrvar storevar;
    IRoperand rowads;
    IRoperand colads;
    IRoperand storeads;
    int row_stride;//行步长
    int elem_size;
}pattern_a;

static int regdef(int regid,Bblock *curblock){
    for(int i=curblock->endcode;i>=curblock->startcode;i--){
        Tac *curtac=&tacset.taccode[i];
        if(curtac->rst.optype==OPreg && curtac->rst.regid==regid)return i;
    }
    return -1;
}

static int front_regdef(Loopbody *loop,int regid,CFG *cfg){//定义不在loop里面
    int head=loop->loophead;
    for(int i=0;i<cfg->bblock[head].frontnum;i++){
        int front=cfg->bblock[head].front[i];
        bool inloop=false;
        for(int j=0;j<loop->bodynum;j++){
            if(loop->loopbody[j]==front){
                inloop=true;
                break;
            }
        }
        if(!inloop){
            int idx=regdef(regid,&cfg->bblock[cfg->bblock[head].front[i]]);
            if(idx!=-1)return idx;
        }
    }
    return -1;
}

static bool ifdef_inloop(int regid, Loopbody *loop, CFG *cfg){
    if(regdef(regid,&cfg->bblock[loop->loophead])!=-1)return true;
    for(int i=0;i<loop->bodynum;i++)if(regdef(regid,&cfg->bblock[loop->loopbody[i]])!=-1)return true;
    for(int i=0;i<loop->endnum;i++)if(regdef(regid,&cfg->bblock[loop->loopend[i]])!=-1)return true;
    return false;
}

static int trace_def(int regid,Bblock *curblock,CFG *cfg){//递归找定义
    int idx=regdef(regid,curblock);
    if(idx!=-1)return idx;
    for(int i=0;i<curblock->frontnum;i++){
        Bblock *frontblock=&cfg->bblock[curblock->front[i]];
        idx=regdef(regid,frontblock);
        if(idx!=-1)return idx;
    }
    return -1;
}

static int finddef_inloop(int regid,Loopbody *loop,CFG *cfg){
    int idx;
    idx=regdef(regid,&cfg->bblock[loop->loophead]);
    if(idx!=-1)return idx;
    for(int i=0;i<loop->bodynum;i++){
        idx=regdef(regid,&cfg->bblock[loop->loopbody[i]]);
        if(idx!=-1)return idx;
    }
    for(int i=0;i<loop->endnum;i++){
        idx=regdef(regid,&cfg->bblock[loop->loopend[i]]);
        if(idx!=-1)return idx;
    }
    return -1;
}

static int *next_vreg;

static int new_reg(CFG *cfg){
    return (*next_vreg)++;
}
static int new_label(){
    return label.labelidx++;
}
static IRoperand op_reg(int id){
    IRoperand op;
    op.optype=OPreg;
    op.regid=id;
    op.regtype=regint;
    op.adstype=adsint;
    return op;
}
static IRoperand op_const(int constnum){
    IRoperand op;
    op.optype=OPconstint;
    op.data.constint=constnum;
    return op;
}
static IRoperand op_label(int id){
    IRoperand op;
    op.optype=OPlabel;
    op.data.labelads=id;
    return op;
}
static IRoperand op_var(int symbolads){
    IRoperand op;
    op.optype=OPvar;
    op.data.symbolads=symbolads;
    return op;
}
static IRoperand op_null(){
    IRoperand op;
    op.optype=OPnull;
    return op;
}
static void emit(Tac *tacarray,int *idx,IRop irop,IRoperand opd1,IRoperand opd2,IRoperand rst){
    Tac temp;
    temp.irop=irop;
    temp.opd1=opd1;
    temp.opd2=opd2;
    temp.rst=rst;
    tacarray[(*idx)++]=temp;
}

static void patterna_transform(CFG *cfg,pattern_a *pat,Loopbody *a_out,int tempsym){//sysy仅有int float,size一定是4
    int mincode=__INT_MAX__,maxcode=-1;
    IRoperand labelbr=tacset.taccode[cfg->bblock[a_out->loophead].endcode].opd1;
    int labelend=cfg->bblock[a_out->loopend[0]].blocklabel;
    for(int i=0;i<a_out->bodynum;i++){
        Bblock *curblock=&cfg->bblock[a_out->loopbody[i]];
        if(curblock->startcode<mincode)mincode=curblock->startcode;
        if(curblock->endcode>maxcode)maxcode=curblock->endcode;
    }
    if(mincode==__INT_MAX__)return;

    int Tsym=pat->loopin.loopend.regid; 
    int isym=pat->loopout.loopreg.regid;     
    int Csym=pat->rowads.data.symbolads;  
    int Asym=pat->colads.data.symbolads;    

    Tac *new_tacs=malloc(sizeof(Tac)*(tacset.codenum+500));
    int pos=0;

    for(int i=0;i<mincode;i++)new_tacs[pos++]=tacset.taccode[i];

    int rowBase=new_reg(cfg);
    int rowBase_=new_reg(cfg);
    emit(new_tacs,&pos,IRlabel,labelbr,op_null(),op_null());

    emit(new_tacs,&pos,IRmul,op_reg(isym),op_const(pat->row_stride),op_reg(rowBase_));
    emit(new_tacs,&pos,IRmov,op_reg(rowBase_),op_null(),op_reg(rowBase));

    int clr_jreg = new_reg(cfg); 
    emit(new_tacs, &pos, IRmov, op_const(0), op_null(), op_reg(clr_jreg));
    int lbl_clr_head = new_label();
    int lbl_clr_body = new_label();
    int lbl_clr_end  = new_label();
    emit(new_tacs, &pos, IRlabel, op_label(lbl_clr_head), op_null(), op_null());
    int clr_cond = new_reg(cfg);
    emit(new_tacs, &pos, IRless, op_reg(clr_jreg), op_reg(Tsym), op_reg(clr_cond));
    emit(new_tacs, &pos, IRbr, op_label(lbl_clr_body), op_label(lbl_clr_end), op_reg(clr_cond));
    emit(new_tacs, &pos, IRlabel, op_label(lbl_clr_body), op_null(), op_null());
    int clr_off = new_reg(cfg);
    emit(new_tacs, &pos, IRmul, op_reg(clr_jreg), op_const(pat->elem_size), op_reg(clr_off));
    int clr_ptr = new_reg(cfg);
    emit(new_tacs, &pos, IRads, op_var(tempsym), op_reg(clr_off), op_reg(clr_ptr));
    emit(new_tacs, &pos, IRstore, op_reg(clr_ptr), op_null(), op_const(0));
    int clr_inc = new_reg(cfg);
    emit(new_tacs, &pos, IRadd, op_reg(clr_jreg), op_const(1), op_reg(clr_inc));
    emit(new_tacs, &pos, IRmov, op_reg(clr_inc), op_null(), op_reg(clr_jreg));
    emit(new_tacs, &pos, IRgoto, op_label(lbl_clr_head), op_null(), op_null());
    emit(new_tacs, &pos, IRlabel, op_label(lbl_clr_end), op_null(), op_null());

    int kreg = new_reg(cfg);

    emit(new_tacs, &pos, IRmov, op_const(0), op_null(), op_reg(kreg));

    int lbl_k_head = new_label();
    int lbl_k_body = new_label();
    int lbl_k_end  = new_label();
    int lbl_j_head = new_label();
    int lbl_j_body = new_label();
    int lbl_j_end  = new_label();

    emit(new_tacs, &pos, IRlabel, op_label(lbl_k_head), op_null(), op_null());

    int k_cond = new_reg(cfg);
    emit(new_tacs, &pos, IRless, op_reg(kreg), op_reg(Tsym), op_reg(k_cond));
    emit(new_tacs, &pos, IRbr, op_label(lbl_k_body), op_label(lbl_k_end), op_reg(k_cond));

    emit(new_tacs, &pos, IRlabel, op_label(lbl_k_body), op_null(), op_null());

    int k4 = new_reg(cfg);
    emit(new_tacs, &pos, IRmul, op_reg(kreg), op_const(pat->elem_size), op_reg(k4));
    int idx_c = new_reg(cfg);
    emit(new_tacs, &pos, IRadd, op_reg(rowBase), op_reg(k4), op_reg(idx_c));
    int c_ptr = new_reg(cfg);
    emit(new_tacs, &pos, IRads, op_var(Csym), op_reg(idx_c), op_reg(c_ptr));
    int c_val = new_reg(cfg);
    emit(new_tacs, &pos, IRload, op_reg(c_ptr), op_null(), op_reg(c_val));

    int jreg = new_reg(cfg);

    emit(new_tacs, &pos, IRmov, op_const(0), op_null(), op_reg(jreg));

    emit(new_tacs, &pos, IRlabel, op_label(lbl_j_head), op_null(), op_null());
    int j_cond = new_reg(cfg);
    emit(new_tacs, &pos, IRless, op_reg(jreg), op_reg(Tsym), op_reg(j_cond));
    emit(new_tacs, &pos, IRbr, op_label(lbl_j_body), op_label(lbl_j_end), op_reg(j_cond));

    emit(new_tacs, &pos, IRlabel, op_label(lbl_j_body), op_null(), op_null());

    int k4096 = new_reg(cfg);
    emit(new_tacs, &pos, IRmul, op_reg(kreg), op_const(pat->row_stride), op_reg(k4096));
    int j4 = new_reg(cfg);
    emit(new_tacs, &pos, IRmul, op_reg(jreg), op_const(pat->elem_size), op_reg(j4));
    int idx_a = new_reg(cfg);
    emit(new_tacs, &pos, IRadd, op_reg(k4096), op_reg(j4), op_reg(idx_a));
    int a_ptr = new_reg(cfg);
    emit(new_tacs, &pos, IRads, op_var(Asym), op_reg(idx_a), op_reg(a_ptr));
    int a_val = new_reg(cfg);
    emit(new_tacs, &pos, IRload, op_reg(a_ptr), op_null(), op_reg(a_val));

    int prod = new_reg(cfg);
    emit(new_tacs, &pos, IRmul, op_reg(c_val), op_reg(a_val), op_reg(prod));
    int t4 = new_reg(cfg);  
    emit(new_tacs, &pos, IRmul, op_reg(jreg), op_const(pat->elem_size), op_reg(t4));
    int t_ptr = new_reg(cfg);
    emit(new_tacs, &pos, IRads, op_var(tempsym), op_reg(t4), op_reg(t_ptr));
    int old_val = new_reg(cfg);
    emit(new_tacs, &pos, IRload, op_reg(t_ptr), op_null(), op_reg(old_val));
    int new_val = new_reg(cfg);
    emit(new_tacs, &pos, IRadd, op_reg(old_val), op_reg(prod), op_reg(new_val));
    emit(new_tacs, &pos, IRstore, op_reg(t_ptr), op_null(), op_reg(new_val));
    int j_inc = new_reg(cfg);
    emit(new_tacs, &pos, IRadd, op_reg(jreg), op_const(1), op_reg(j_inc));
    emit(new_tacs, &pos, IRmov, op_reg(j_inc), op_null(), op_reg(jreg));
    emit(new_tacs, &pos, IRgoto, op_label(lbl_j_head), op_null(), op_null());
    emit(new_tacs, &pos, IRlabel, op_label(lbl_j_end), op_null(), op_null());
    int k_inc = new_reg(cfg);
    emit(new_tacs, &pos, IRadd, op_reg(kreg), op_const(1), op_reg(k_inc));
    emit(new_tacs, &pos, IRmov, op_reg(k_inc), op_null(), op_reg(kreg));
    emit(new_tacs, &pos, IRgoto, op_label(lbl_k_head), op_null(), op_null());
    emit(new_tacs, &pos, IRlabel, op_label(lbl_k_end), op_null(), op_null());

    emit(new_tacs, &pos, IRmov, op_const(0), op_null(), op_reg(jreg));
    int lbl_copy_head = new_label();
    int lbl_copy_body = new_label();
    int lbl_copy_end  = labelend;
    emit(new_tacs, &pos, IRlabel, op_label(lbl_copy_head), op_null(), op_null());
    int copy_cond = new_reg(cfg);
    emit(new_tacs, &pos, IRless, op_reg(jreg), op_reg(Tsym), op_reg(copy_cond));
    emit(new_tacs, &pos, IRbr, op_label(lbl_copy_body), op_label(lbl_copy_end), op_reg(copy_cond));
    emit(new_tacs, &pos, IRlabel, op_label(lbl_copy_body), op_null(), op_null());
    int tj4 = new_reg(cfg);
    emit(new_tacs, &pos, IRmul, op_reg(jreg), op_const(pat->elem_size), op_reg(tj4));
    int tj_ptr = new_reg(cfg);
    emit(new_tacs, &pos, IRads, op_var(tempsym), op_reg(tj4), op_reg(tj_ptr));
    int tj_val = new_reg(cfg);
    emit(new_tacs, &pos, IRload, op_reg(tj_ptr), op_null(), op_reg(tj_val));
    int aj_offs = new_reg(cfg);
    emit(new_tacs, &pos, IRadd, op_reg(rowBase), op_reg(tj4), op_reg(aj_offs));
    int aj_ptr = new_reg(cfg);
    emit(new_tacs, &pos, IRads, op_var(Asym), op_reg(aj_offs), op_reg(aj_ptr));
    emit(new_tacs, &pos, IRstore, op_reg(aj_ptr), op_null(), op_reg(tj_val));
    int j2_inc = new_reg(cfg);
    emit(new_tacs, &pos, IRadd, op_reg(jreg), op_const(1), op_reg(j2_inc));
    emit(new_tacs, &pos, IRmov, op_reg(j2_inc), op_null(), op_reg(jreg));
    emit(new_tacs, &pos, IRgoto, op_label(lbl_copy_head), op_null(), op_null());

    for(int i=maxcode+1;i<tacset.codenum;i++){
        new_tacs[pos++]=tacset.taccode[i];
    }
    free(tacset.taccode);
    tacset.taccode=new_tacs;
    tacset.codenum=pos;
    memset(label.labelset,-1,sizeof(int)*label.labelsize);
    for(int i=0;i<pos;i++){
        if(tacset.taccode[i].irop==IRlabel){
            int id=tacset.taccode[i].opd1.data.labelads;
            label.labelset[id]=i;
        }
    }
}

static void PATTERN_a(CFG *cfg,int *ifchange){
    Loopbody *a_in=NULL,*a_mid=NULL,*a_out=NULL;
    bool findflag=false;
    for(int i=0;i<loopset.loopnum;i++){
        a_in=NULL;
        a_mid=NULL;
        a_out=NULL;
        int curloop=loopset.looporder[i];
        a_in=&loopset.loops[curloop];
        for(int j=i+1;j<loopset.loopnum;j++){
            int canmid=loopset.looporder[j];
            if(ifadomb(loopset.loops[canmid].loophead,a_in->loophead)){
                for(int k=0;k<loopset.loops[canmid].bodynum;k++)if(loopset.loops[canmid].loopbody[k]==a_in->loophead){
                    a_mid=&loopset.loops[canmid];
                    break;
                }
                if(!a_mid)for(int k=0;k<loopset.loops[canmid].endnum;k++)if(loopset.loops[canmid].loopend[k]==a_in->loophead){
                    a_mid=&loopset.loops[canmid];
                    break;
                }
            }
            if(a_mid!=NULL){
                for(int k=j+1;k<loopset.loopnum;k++){
                    int canout=loopset.looporder[k];
                    if(ifadomb(loopset.loops[canout].loophead,a_mid->loophead)){
                        for(int t=0;t<loopset.loops[canout].bodynum;t++)if(loopset.loops[canout].loopbody[t]==a_mid->loophead){
                            a_out=&loopset.loops[canout];
                            findflag=true;
                            break;
                        }
                        if(!a_out)for(int t=0;t<loopset.loops[canout].endnum;t++)if(loopset.loops[canout].loopend[t]==a_mid->loophead){
                            a_out=&loopset.loops[canout];
                            findflag=true;
                            break;
                        }
                    }
                    if(findflag)break;

                }
            }
            if(findflag)break;
        }
        if(findflag)break;
    }
    if(findflag){//命中三层循环，开始检测模式
        //printf("out:block%d\tmid:block%d\tin:block%d\n",a_out->loophead,a_mid->loophead,a_in->loophead);
        Loopbody **ijk=(Loopbody**)malloc(sizeof(Loopbody*)*3);
        ijk[0]=a_in;
        ijk[1]=a_mid;
        ijk[2]=a_out;
        loopvar loopvars[3];
        bool iffine=true;
        for(int i=0;i<3;i++){
            Loopbody *curloop=ijk[i];
            Bblock *head=&cfg->bblock[curloop->loophead];//在这里可以通过判断语句找到end和循环变量
            int iffind=-1;
            for(int j=head->endcode;j>=head->startcode;j--){
                Tac *curtac=&(tacset.taccode[j]);
                if(curtac->irop==IRbr && curtac->rst.optype==OPreg){
                    IRoperand brrst=curtac->rst;
                    for(int k=j-1;k>=head->startcode;k--){
                        Tac *condtac=&(tacset.taccode[k]);
                        if(condtac->irop==IRless || condtac->irop==IRlequal){//add模式
                            if(condtac->rst.regid==brrst.regid){
                                loopvars[i].loopreg=condtac->opd1;
                                iffind=condtac->opd1.regid;
                                loopvars[i].loopend=condtac->opd2;
                                break;
                            }
                        }
                    }
                    break;
                }
            }
            if(iffind==-1){iffine=false;break;}
            int begindef=trace_def(loopvars[i].loopreg.regid,head,cfg);
            if(begindef!=-1){
                if(tacset.taccode[begindef].irop==IRmov)loopvars[i].loopbegin=tacset.taccode[begindef].opd1;
            }
            bool ifstep=false;
            for(int j=0;j<curloop->bodynum;j++){
                Bblock *bodyblock=&cfg->bblock[curloop->loopbody[j]];
                for(int k=bodyblock->startcode;k<=bodyblock->endcode;k++){
                    Tac *temp=&tacset.taccode[k];
                    if(temp->irop==IRadd && temp->opd1.optype==OPreg && temp->opd1.regid==loopvars[i].loopreg.regid 
                        && temp->opd2.optype==OPconstint && temp->opd2.data.constint==1){
                        IRoperand addrst=temp->rst;
                        for(int m=k+1;m<=bodyblock->endcode;m++){
                            if(tacset.taccode[m].irop==IRmov){
                                if(tacset.taccode[m].opd1.regid==addrst.regid && tacset.taccode[m].rst.regid==loopvars[i].loopreg.regid){
                                    ifstep=true;loopvars[i].step=1;break;
                                }
                            }
                        }
                    }
                }
                if(ifstep)break;
            }
            if(!ifstep){//没在body里面找到，就在end找，其实一般是在end
                for(int j=0;j<curloop->endnum;j++){
                    Bblock *endblock=&cfg->bblock[curloop->loopend[j]];
                    for(int k=endblock->startcode;k<=endblock->endcode;k++){
                        Tac *temp=&tacset.taccode[k];
                        if(temp->irop==IRadd && temp->opd1.optype==OPreg && temp->opd1.regid==loopvars[i].loopreg.regid 
                            && temp->opd2.optype==OPconstint && temp->opd2.data.constint==1){
                            IRoperand addrst=temp->rst;
                            for(int m=k+1;m<=endblock->endcode;m++){
                                if(tacset.taccode[m].irop==IRmov){
                                    if(tacset.taccode[m].opd1.regid==addrst.regid && tacset.taccode[m].rst.regid==loopvars[i].loopreg.regid){
                                        ifstep=true;loopvars[i].step=1;break;
                                    }
                                }
                            }
                        }
                    }
                    if(ifstep)break;
                }
            }
            if(!ifstep){iffine=false;break;}
        }
        if(!iffine)return;
        //printf("have steped!\n");
        int reducation_regid=-1;
        IRoperand reducation;
        for(int j=0;j<cfg->bblock[a_in->loophead].frontnum;j++){
            int front=cfg->bblock[a_in->loophead].front[j];
            bool in_in=false;
            for(int k=0;k<a_mid->bodynum;k++)if(a_in->loopbody[k]==front){in_in=true;break;}
            if(in_in)continue;
            for(int k=cfg->bblock[front].startcode;k<=cfg->bblock[front].endcode;k++){
                Tac *temp=&tacset.taccode[k];
                if(temp->irop==IRmov && temp->opd1.optype==OPconstint && temp->opd1.data.constint==0 && temp->rst.optype==OPreg && 
                temp->rst.regid!=loopvars[0].loopreg.regid){
                    reducation_regid=temp->rst.regid;
                    reducation=temp->rst;
                    break;
                }
            }
            if(reducation_regid!=-1)break;
        }
        if(reducation_regid==-1)return;
        //printf("find re! id is %d\n",reducation_regid);
        bool has_mul_add=false;
        for(int j=0;j<a_in->bodynum;j++){
            Bblock *curblock=&cfg->bblock[a_in->loopbody[j]];
            for(int k=curblock->startcode;k<=curblock->endcode;k++){
                Tac *temp=&tacset.taccode[k];
                if(temp->irop==IRadd && temp->opd1.regid==reducation_regid && temp->rst.optype==OPreg){
                    int prod_reg=temp->opd2.regid;
                    int mul_tac=finddef_inloop(prod_reg,a_in,cfg);
                    if(mul_tac!=-1){
                        Tac *mul=&tacset.taccode[mul_tac];
                        if(mul->irop==IRmul && mul->opd1.optype==OPreg && mul->opd2.optype==OPreg){
                            has_mul_add=true;break;
                        }
                    }
                }
            }
            if(has_mul_add)break;
        }
        if(!has_mul_add){
            for(int j=0;j<a_in->endnum;j++){
                Bblock *curblock=&cfg->bblock[a_in->loopend[j]];
                for(int k=curblock->startcode;k<=curblock->endcode;k++){
                    Tac *temp=&tacset.taccode[k];
                    if(temp->irop==IRadd && temp->opd1.regid==reducation_regid && temp->rst.optype==OPreg){
                        int prod_reg=temp->opd2.regid;
                        int mul_tac=finddef_inloop(prod_reg,a_in,cfg);
                        if(mul_tac!=-1){
                            //printf("findit!\n");
                            Tac *mul=&tacset.taccode[mul_tac];
                            if(mul->irop==IRmul && mul->opd1.optype==OPreg && mul->opd2.optype==OPreg){
                                has_mul_add=true;break;
                            }
                        }
                    }
                }
                if(has_mul_add)break;
            }
        }
        if(!has_mul_add)return;
        //printf("find mul add!\n");
        bool has_store=false;
        int store_tac=-1;
        for(int j=0;j<a_mid->endnum;j++){
            Bblock *end=&cfg->bblock[a_mid->loopend[j]];
            for(int i=end->startcode;i<=end->endcode;i++){
                Tac *temp=&tacset.taccode[i];
                if(temp->irop==IRstore && temp->rst.optype==OPreg && temp->rst.regid==reducation_regid){
                    has_store=true;
                    store_tac=i;
                    break;
                }
            }
            if(has_store)break;
        }
        if(!has_store)return;
        //printf("findstore!\n");
        Tac *storeopd1=&tacset.taccode[store_tac];
        int store_addr_reg=storeopd1->opd1.regid;
        int addr_def_tac=finddef_inloop(store_addr_reg,a_mid,cfg);//找到了addr指令,现在找add指令
        IRoperand storeads=tacset.taccode[addr_def_tac].opd1;
        int addr12=finddef_inloop(tacset.taccode[addr_def_tac].opd2.regid,a_mid,cfg);
        Addrvar storevar;
        storevar.type=row;
        bool store_ok=false;
        if(addr_def_tac!=-1){
            Tac *addr_def=&tacset.taccode[addr12];
            if(addr_def->irop==IRadd && addr_def->opd1.optype==OPreg && addr_def->opd2.optype==OPreg){
                storevar.addr1.optype=OPreg;
                storevar.addr1.regid=addr_def->opd1.regid;
                storevar.addr2.optype=OPreg;
                storevar.addr2.regid=addr_def->opd2.regid;
                store_ok=true;
            }
        }
        if(!store_ok)return;
        //printf("storefind!\n");
        int load_tacs[2];
        int load_count=0;
        for(int j=0;j<a_in->bodynum;j++){
            Bblock *curblock=&cfg->bblock[a_in->loopbody[j]];
            for(int k=curblock->startcode;k<=curblock->endcode && load_count<2;k++){
                Tac *temp=&tacset.taccode[k];
                if(temp->irop==IRload && temp->opd1.optype==OPreg){
                    load_tacs[load_count++]=k;
                }
            }
        }
        if(load_count!=2){
            for(int j=0;j<a_in->endnum;j++){
                Bblock *curblock=&cfg->bblock[a_in->loopend[j]];
                for(int k=curblock->startcode;k<=curblock->endcode && load_count<2;k++){
                    Tac *temp=&tacset.taccode[k];
                    if(temp->irop==IRload && temp->opd1.optype==OPreg){
                        load_tacs[load_count++]=k;
                    }
                }
            }
        }
        if(load_count!=2)return;
        //printf("findload!\n");

        int load_addr_reg[2];
        for(int i=0;i<2;i++){
            Tac *ld=&tacset.taccode[load_tacs[i]];
            load_addr_reg[i]=ld->opd1.regid;
        }
        Addrvar addr_info[2];
        IRoperand loadads[2];
        int row_stride_val=-1,elem_size_val=-1;
        bool addr_ok=true;
        for(int i=0;i<2;i++){
            int def_tac=finddef_inloop(load_addr_reg[i],a_in,cfg);//现在找到一条addr
            loadads[i]=tacset.taccode[def_tac].opd1;
            int addr12=finddef_inloop(tacset.taccode[def_tac].opd2.regid,a_in,cfg);
            if(addr12==-1){addr_ok=false;break;}
            Tac *def=&tacset.taccode[addr12];
            if(def->irop!=IRadd || def->opd1.optype!=OPreg || def->opd2.optype!=OPreg){
                addr_ok=false;break;
            }
            addr_info[i].addr1.regid=def->opd1.regid;
            addr_info[i].addr2.regid=def->opd2.regid;
            int mul_tac2=finddef_inloop(addr_info[i].addr2.regid,a_in,cfg);
            bool is_row=false;
            if(mul_tac2!=-1){
                Tac *mul=&tacset.taccode[mul_tac2];
                if(mul->irop==IRmul && mul->opd1.optype==OPreg && mul->opd1.regid==loopvars[0].loopreg.regid && mul->opd2.optype==OPconstint){
                    int val=mul->opd2.data.constint;
                    is_row=true;
                    if(elem_size_val==-1)
                        elem_size_val=val;
                    else if(elem_size_val!=val){addr_ok=false;break;}
                }
            }
            if(!is_row){
                int mul_tac1=finddef_inloop(addr_info[i].addr1.regid,a_in,cfg);
                if(mul_tac1!=-1){
                    Tac *mul = &tacset.taccode[mul_tac1];
                    if(mul->irop==IRmul && mul->opd1.optype==OPreg && mul->opd1.regid==loopvars[0].loopreg.regid && mul->opd2.optype==OPconstint){
                        int val=mul->opd2.data.constint;
                        addr_info[i].type=col;
                        if(row_stride_val==-1)
                            row_stride_val=val;
                        else if(row_stride_val!=val)
                            {addr_ok=false;break;}
                    }
                    else{addr_ok=false;break;}
                }
                else{addr_ok=false;break;}
            }
            else{
                addr_info[i].type=row;
            }
            // int mul_tac=finddef_inloop(addr_info[i].addr2.regid,a_in,cfg);
            // bool is_row=false;
            // if(mul_tac!=-1){
            //     Tac *mul=&tacset.taccode[mul_tac];
            //     if(mul->irop==IRmul && mul->opd1.optype==OPreg && mul->opd1.regid==loopvars[0].loopreg.regid &&
            //         mul->opd2.optype==OPconstint && mul->opd2.data.constint==4){
            //         is_row=true;
            //     }
            // }
            // if(!is_row){
            //     mul_tac=finddef_inloop(addr_info[i].addr1.regid,a_in,cfg);
            //     if(mul_tac!=-1){
            //         Tac *mul=&tacset.taccode[mul_tac];
            //         if(mul->irop==IRmul && mul->opd1.optype==OPreg && mul->opd1.regid ==loopvars[0].loopreg.regid &&
            //             mul->opd2.optype==OPconstint && mul->opd2.data.constint==4096){
            //             addr_info[i].type=col;
            //         }
            //     }
            //     else{
            //         addr_ok=false;break;
            //     }
            // }
            // else{
            //     addr_info[i].type=row;
            // }
        }
        if(!addr_ok)return;
        //printf("findaddr!\n");
        pattern_a pat;
        Addrvar *loadrow=NULL,*loadcol=NULL;
        for(int i=0;i<2;i++){
            if(addr_info[i].type==row){
                if(!loadrow){
                    pat.rowads=loadads[i];
                    loadrow=&addr_info[i];
                }
                else{addr_ok=false;break;}
            }
            else{
                if(!loadcol){
                    pat.colads=loadads[i];
                    loadcol=&addr_info[i];
                }
                else{addr_ok=false;break;}
            }
        }
        if(!addr_ok || !loadrow || !loadcol)return;
        bool pure=true;//需要确保这个加法是连续的
        for(int j=-1;j<a_in->bodynum;j++) {
            Bblock *curblock=(j==-1)?&cfg->bblock[a_in->loophead]:&cfg->bblock[a_in->loopbody[j]];
            for(int k=curblock->startcode;k<=curblock->endcode;k++){
                Tac *t=&tacset.taccode[k];
                switch(t->irop){
                    case IRadd:
                        if(!(t->opd1.regid==reducation_regid || t->opd2.regid==reducation_regid)){
                        }
                        break;
                    case IRmul:
                        if(!((t->opd2.optype==OPconstint && (t->opd2.data.constint==4 || t->opd2.data.constint==row_stride_val)) ||
                            (t->opd1.optype==OPconstint && (t->opd1.data.constint==4 || t->opd1.data.constint==row_stride_val)) ))
                            pure=false;
                        break;
                    case IRload:
                        {
                            int addr_tac=finddef_inloop(t->opd1.regid,a_in,cfg);
                            if(addr_tac!=-1){
                                Tac *addr=&tacset.taccode[addr_tac];
                                if (addr->irop != IRads) pure = false;
                                else if(addr->opd1.data.symbolads!=pat.rowads.data.symbolads && addr->opd1.data.symbolads!=pat.colads.data.symbolads)pure=false;
                            }
                            else pure=false;
                        }
                        break;
                    case IRstore:
                        pure = false; break; 
                    case IRbr:
                        if(j!=-1)pure=false;break;
                    case IRcall:pure=false;break;
                    case IRmod: case IRdiv: case IRsub:case IRequal: case IRnequal: case IRmore: case IRlequal:case IRmequal: case IRless:
                        if(j!=-1 || t->irop!=IRless)pure=false;
                        break;
                    default:break;
                }
                if(!pure)break;
            }
            if(!pure)break;
        }
        if(!pure)return;

        pat.loopin=loopvars[0];
        pat.loopmid=loopvars[1];
        pat.loopout=loopvars[2];
        pat.reduction=reducation;
        pat.ifstore_in_mid=true;
        pat.load_row=true;
        pat.load_col=true;
        pat.loadrow=*loadrow;
        pat.loadcol=*loadcol;
        pat.storevar=storevar;
        pat.storeads=storeads;
        pat.row_stride=row_stride_val;
        pat.elem_size=elem_size_val;
        //printf("Pattern A matched: i=r%d, j=r%d, k=r%d, sum=r%d\n",loopvars[2].loopreg.regid,loopvars[1].loopreg.regid,loopvars[0].loopreg.regid,reducation_regid);
        int tempads=hashads("temparray");
        IRoperand temparray;
        temparray.optype=OPvar;temparray.data.symbolads=tempads;
        symbolset.sets[tempads].type.base=(symbolset.sets[storeads.data.symbolads].type.base);
        symbolset.sets[tempads].type.ndim=1;symbolset.sets[tempads].type.dim=(int*)malloc(sizeof(int));
        int tempdim=symbolset.sets[storeads.data.symbolads].type.dim[symbolset.sets[storeads.data.symbolads].type.ndim-1];//最低维
        symbolset.sets[tempads].type.dim[0]=tempdim;
        symbolset.sets[tempads].type.ifconst=false;symbolset.sets[tempads].type.ifvar=true;
        symbolset.sets[tempads].symname="temparray";symbolset.sets[tempads].infor.var.inited=false;symbolset.sets[tempads].infor.var.isparam=false;
        symbolset.sets[tempads].infor.var.ifglobal=true;symbolset.sets[tempads].infor.var.offset=-1;

        patterna_transform(cfg,&pat,a_out,tempads);
        *ifchange=1;
    }
}

static void LOOP_free(CFG *cfg){
    for(int i=0;i<loopset.loopvolume;i++){
        free(loopset.loops[i].loopbody);
        free(loopset.loops[i].loopend);
    }
    free(loopset.loops);
    free(loopset.looporder);
    free(backedge.beginnode);
    free(backedge.endnode);
    free(curdominfo.domin);
    free(curdominfo.domout);
    for(int i=0;i<cfg->blocknum;i++)free(curdomtree->bucket[i]);
    free(curdomtree->bucket);
    free(curdomtree->pernum);
    free(curdomtree);
}

void LOOP_tran(int *ifchange){
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        next_vreg=&(roughbb.funcsymbolset[i]->infor.func.vregnum);
        int *idom=lengauer_tarjan(cfg);
        curdomtree=init_domtree(cfg->blocknum);
        for(int j=1;j<cfg->blocknum;j++){//入口块不要
            curdomtree->bucket[idom[j]][curdomtree->pernum[idom[j]]++]=j;
        }
        curdominfo.domin=(int*)calloc(cfg->blocknum,sizeof(int));
        curdominfo.domout=(int*)calloc(cfg->blocknum,sizeof(int));
        int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
        int index=0;
        looptran_dfsinfo(&index,visited,0);//支配判断需要，先进后出原则
        free(visited);

        backedge.volume=30;
        backedge.beginnode=(int*)malloc(sizeof(int)*30);
        backedge.endnode=(int*)malloc(sizeof(int)*30);
        backedge.edgenum=0;
        backedgeinfo(cfg);//回边构造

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
        orderloop();

        // printf("looporder:\t");
        // for(int j=0;j<loopset.loopnum;j++){
        //     printf("loop%d\t",loopset.looporder[j]);
        // }
        // printf("\n");
        // for(int j=0;j<loopset.loopnum;j++){
        //     printf("loop%d\n",j);
        //     printf("loophead:block%d\t",loopset.loops[j].loophead);
        //     for(int k=0;k<loopset.loops[j].endnum;k++)printf("loopend:%d\t",loopset.loops[j].loopend[k]);
        //     for(int k=0;k<loopset.loops[j].bodynum;k++)printf("loopbody:%d\t",loopset.loops[j].loopbody[k]);
        //     printf("\n");
        // }
        if(loopset.loopnum>2)PATTERN_a(cfg,ifchange);

        LOOP_free(cfg);
    }
}