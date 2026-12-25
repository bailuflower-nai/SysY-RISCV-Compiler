#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Symbolset symbolset;
extern Tacset tacset;
extern int **all_version_statistics;

typedef struct Bucket{
    int **bucket;
    int *pernum;
}Bucket;

extern Bucket **alldomtree;

int **gvn_vnset;

typedef struct Constset{
    int volume;
    int *constvn;
    __uint64_t *key;
    int constnum;
}Constset;

Constset constset;

int vnnum=1;

typedef struct dominfo{
    int *domin;
    int *domout;
}dominfo;

dominfo gvn_dominfo;

typedef struct Argstack{
    IRoperand **stack;
    int *blockid;
    IRoperand *funcallrst;
    int nfparam;
    int volume;
    int size;
}Argstack;

Argstack *argstack;

int *gvn_tacset;
bool *ifstored;
int *fromblock;
bool *ifreplaced_tac;
bool **ifreplaced_phi;

extern bool *pure_function_analysis;

void gvnprintiropd(IRoperand temp) {
    char buf[20];
    switch (temp.optype) {
        case OPnull:snprintf(buf, sizeof(buf), "null");break;
        case OPconstint:snprintf(buf, sizeof(buf), "%d", temp.data.constint);break;
        case OPconstfloat:snprintf(buf, sizeof(buf), "%.2f", temp.data.constfloat);break;
        case OPlabel:snprintf(buf, sizeof(buf), "label:%d", temp.data.labelads);break;
        case OPreg:snprintf(buf, sizeof(buf), "reg:%%%d", temp.regid);break;
        case OPvar:snprintf(buf, sizeof(buf), "%s", symbolset.sets[temp.data.symbolads].symname);break;
        default:snprintf(buf, sizeof(buf), "false");
    }
    printf("%-15s", buf);
}

void gvn_dfsinfo(int *index,int *visited,int curblock,int curdomtree){
    if(visited[curblock])return;
    visited[curblock]=1;
    gvn_dominfo.domin[curblock]=(*index)++;
    for(int i=0;i<alldomtree[curdomtree]->pernum[curblock];i++){
        int next=alldomtree[curdomtree]->bucket[curblock][i];
        gvn_dfsinfo(index,visited,next,curdomtree);
    }
    gvn_dominfo.domout[curblock]=(*index)++;
}

int gvn_ifadomb(dominfo curdominfo,int blocka,int blockb){
    if(curdominfo.domin[blocka]<=curdominfo.domin[blockb] && curdominfo.domout[blocka]>=curdominfo.domout[blockb])return 1;
    return 0;
}

int addin_constset(__uint64_t opdconst){
    if(constset.constnum>=constset.volume){//重哈希
        constset.volume*=2;
        int *tempconstvn=(int*)calloc(constset.volume,sizeof(int));
        __uint64_t *tempkey=(__uint64_t*)malloc(sizeof(__uint64_t)*(constset.volume));
        for(int i=0;i<constset.volume/2;i++){
            if(constset.constvn[i]){
                __uint64_t curkey=constset.key[i];
                int newads=(curkey*0x9E3779B97F4A7C15ULL)%constset.volume;
                if(tempconstvn[newads]==0){
                    tempkey[newads]=curkey;
                    tempconstvn[newads]=constset.constvn[i];
                }
                else{
                    while(tempconstvn[newads]){
                        newads=(newads+1)%constset.volume;
                    }
                    tempconstvn[newads]=constset.constvn[i];
                    tempkey[newads]=curkey;
                }
            }
        }
        int *temp1=constset.constvn;
        __uint64_t *temp2=constset.key;
        constset.constvn=tempconstvn;
        constset.key=tempkey;
        free(temp1);
        free(temp2);
    }
    int ads=(opdconst*0x9E3779B97F4A7C15ULL)%constset.volume;//黄金比例,2^64/1.618
    if(constset.constvn[ads]==0){
        constset.key[ads]=opdconst;
        constset.constvn[ads]=vnnum++;
        constset.constnum++;
//        printf("set:%11lu,%d\n",opdconst,vnnum-1);
    }
    else{
        while(constset.constvn[ads]){
            if(constset.key[ads]==opdconst)return constset.constvn[ads];
            ads=(ads+1)%constset.volume;
        }
        constset.constvn[ads]=vnnum++;
        constset.constnum++;
//        printf("set:%11lu,%d\n",opdconst,vnnum-1);
        constset.key[ads]=opdconst;
    }
    return constset.constvn[ads];
}

void vnconfig(IRoperand *opd){
    if(opd->optype==OPconstfloat){
        __uint64_t opdconst;
        memcpy(&opdconst,&(opd->data.constfloat),sizeof(opd->data.constfloat));
        opd->regid=addin_constset(opdconst);
    }
    if(opd->optype==OPconstint){
        __uint64_t opdconst=(__uint64_t)(__int64_t)opd->data.constint;//无符号64位，统一标准,避免频繁地constfloat，int判断
        opd->regid=addin_constset(opdconst);
    }
    if(opd->optype==OPreg){
        //printf("regid:%d  version:%d,  vn:%d\n",opd->regid,opd->version,vnnum);
        if(gvn_vnset[opd->regid][opd->version]==0)gvn_vnset[opd->regid][opd->version]=vnnum++;
    }
    if(opd->optype==OPvar){
        //printf("%s   vn:%d\n",symbolset.sets[opd->data.symbolads].symname,vnnum);
        if(symbolset.sets[opd->data.symbolads].vn==0)symbolset.sets[opd->data.symbolads].vn=vnnum++;
    }
}

int getvn(IRoperand opd){
    if(opd.optype==OPvar)return symbolset.sets[opd.data.symbolads].vn;
    if(opd.optype==OPreg)return gvn_vnset[opd.regid][opd.version];
    if(opd.optype==OPconstint)return opd.regid;
    if(opd.optype==OPconstfloat)return opd.regid;
    return -1;
}

void add_phivn(Phiset *curphiset,Bblock *curblock){
    for(int i=0;i<curphiset->phinum;i++){
        phi *curphi=&(curphiset->phicode[i]);
        vnconfig(&(curphi->phiid));
        if(curphi->argset){
            for(int j=0;j<curblock->frontnum;j++){
                vnconfig(&(curphi->argset[j]));
            }
        }
    }
}

void add_opvn(Bblock *curblock){//因为指令涉及mov，所以还是专门设计一个vnset来修改vn比较好
    for(int i=curblock->startcode;i<=curblock->endcode;i++){
        Tac *curtac=&(tacset.taccode[i]);
        switch(curtac->irop){
            case IRadd:case IRmul:case IRsub:case IRdiv:case IRmod:case IRequal:case IRnequal:case IRmore:case IRless:
            case IRmequal:case IRlequal:
            vnconfig(&(curtac->opd1));vnconfig(&(curtac->opd2));vnconfig(&(curtac->rst));
            break;
            case IRload:
            vnconfig(&(curtac->opd1));vnconfig(&(curtac->rst));
            break;
            case IRstore:
            vnconfig(&(curtac->opd1));vnconfig(&(curtac->opd2));vnconfig(&(curtac->rst));
            break;
            case IRparam:case IRcall:case IRbr:
            if(curtac->rst.optype==OPreg)vnconfig(&(curtac->rst));
            break;
            case IRarg:case IRreturn:
            if(curtac->opd1.optype==OPreg)vnconfig(&(curtac->opd1));
            break;
            case IRads:
            vnconfig(&(curtac->opd1));vnconfig(&(curtac->opd2));vnconfig(&(curtac->rst));
            break;
            case IRmov:
            vnconfig(&(curtac->opd1));
            gvn_vnset[curtac->rst.regid][curtac->rst.version]=getvn(curtac->opd1);
            break;
            default:break;
        }
    }
}

void gvn_replace(CFG *cfg,IRoperand curopd,IRoperand rstopd){//替换是沿着支配树的，不是无节制的，注意
    for(int i=0;i<cfg->blocknum;i++){
        Bblock *curblock=&(cfg->bblock[i]);
        Phiset *curphiset=&(curblock->phiset);
        for(int j=0;j<curphiset->phinum;j++){
            phi *curphi=&(curphiset->phicode[j]);
            if(curphi->argset){
                for(int k=0;k<curblock->frontnum;k++){
                    if(curphi->argset[k].optype==OPreg){
                        if(curphi->argset[k].regid==curopd.regid && curphi->argset[k].version==curopd.version){
                            if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                            curphi->argset[k]=rstopd;
                        }
                    }
                }
            }
        }
        for(int j=curblock->startcode;j<=curblock->endcode;j++){
            Tac *curtac=&(tacset.taccode[j]);
            switch(curtac->irop){
                case IRadd:case IRmul:case IRsub:case IRdiv:case IRmod:case IRequal:case IRnequal:case IRmore:case IRless:
                case IRmequal:case IRlequal:
                if(curtac->opd1.optype==OPreg)if(curtac->opd1.regid==curopd.regid && curtac->opd1.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->opd1=rstopd;
                }
                if(curtac->opd2.optype==OPreg)if(curtac->opd2.regid==curopd.regid && curtac->opd2.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->opd2=rstopd;
                }
                break;
                case IRads:
                if(curtac->opd1.optype==OPreg)if(curtac->opd1.regid==curopd.regid && curtac->opd1.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->opd1=rstopd;
                }
                if(curtac->opd2.optype==OPreg)if(curtac->opd2.regid==curopd.regid && curtac->opd2.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->opd2=rstopd;
                }
                break;
                case IRarg:case IRreturn:
                if(curtac->opd1.optype==OPreg)if(curtac->opd1.regid==curopd.regid && curtac->opd1.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->opd1=rstopd;
                }
                break;
                case IRstore:
                if(curtac->opd1.optype==OPreg)if(curtac->opd1.regid==curopd.regid && curtac->opd1.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->opd1=rstopd;
                }
                if(curtac->opd2.optype==OPreg)if(curtac->opd2.regid==curopd.regid && curtac->opd2.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->opd2=rstopd;
                }
                if(curtac->rst.optype==OPreg)if(curtac->rst.regid==curopd.regid && curtac->rst.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->rst=rstopd;
                }
                break;
                case IRbr:
                if(curtac->rst.optype==OPreg)if(curtac->rst.regid==curopd.regid && curtac->rst.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->rst=rstopd;
                }
                break;
                case IRload:
                if(curtac->opd1.optype==OPreg)if(curtac->opd1.regid==curopd.regid && curtac->opd1.version==curopd.version){
                    if(rstopd.optype==OPreg)gvn_vnset[curopd.regid][curopd.version]=gvn_vnset[rstopd.regid][rstopd.version];
                    curtac->opd1=rstopd;
                }
                break;
                default:break;
            }
        }
    }
}

void check_tac(CFG *cfg,int curblockid,int curtaccode,IRop irop,IRoperand opd1,IRoperand opd2,int *endflag){
    int vn1=getvn(opd1);
    int vn2=getvn(opd2);
    if(irop==IRstore)vn2=-1;
    unsigned long djb2=5381;
    int i=0;
    if(vn1>vn2){
        int temp=vn1;
        vn1=vn2;
        vn2=temp;
    }
    if(irop==IRstore){
        djb2=((djb2 << 5)+djb2)+IRload;
    }
    else djb2=((djb2 << 5)+djb2)+irop;
    djb2=((djb2 << 5)+djb2)+vn1;
    djb2=((djb2 << 5)+djb2)+vn2;
    int tempads=djb2%(tacset.codenum*2);
    if(gvn_tacset[tempads]==0 && irop!=IRstore){
        gvn_tacset[tempads]=curtaccode;
        fromblock[tempads]=curblockid;
    }
    else{
        bool replaced=false;
        int check_index=0;
        while(gvn_tacset[tempads]){
            if(tacset.taccode[gvn_tacset[tempads]].irop==tacset.taccode[curtaccode].irop
                 || (tacset.taccode[gvn_tacset[tempads]].irop==IRload && tacset.taccode[curtaccode].irop==IRstore)){
                int tempvn1=getvn(tacset.taccode[gvn_tacset[tempads]].opd1);
                int tempvn2=getvn(tacset.taccode[gvn_tacset[tempads]].opd2);
                if(tempvn1>tempvn2){
                    int temp=tempvn1;
                    tempvn1=tempvn2;
                    tempvn2=temp;
                }
                if(tempvn1==vn1 && tempvn2==vn2){
                    if(!ifreplaced_tac[curtaccode] && gvn_ifadomb(gvn_dominfo,fromblock[tempads],curblockid)){
                        if(irop==IRstore){
                            ifreplaced_tac[curtaccode]=false;
                            ifstored[gvn_tacset[tempads]]=true;
                        }
                        else{
                            if(irop==IRload && ifstored[gvn_tacset[tempads]]){//命中load并且这个load已经stored
                                // gvnprintiropd(tacset.taccode[gvn_tacset[tempads]].opd1);
                                // gvnprintiropd(tacset.taccode[curtaccode].opd1);
                                // while(gvn_tacset[tempads]){
                                //     tempads=(tempads+1)%tacset.codenum;
                                // }
                                // gvn_tacset[tempads]=curtaccode;
                                // fromblock[tempads]=curblockid;
                                // ifstored[gvn_tacset[tempads]]=false;
                            }
                            else{
                                // if(irop==IRload){
                                //     gvnprintiropd(tacset.taccode[gvn_tacset[tempads]].opd1);
                                //     gvnprintiropd(tacset.taccode[gvn_tacset[tempads]].rst);
                                //     printf("\n");
                                //     gvnprintiropd(tacset.taccode[curtaccode].opd1);
                                //     gvnprintiropd(tacset.taccode[curtaccode].rst);
                                //     printf("\n");
                                // }
                                *endflag=1;
                                ifreplaced_tac[curtaccode]=true;
                                gvn_replace(cfg,tacset.taccode[curtaccode].rst,tacset.taccode[gvn_tacset[tempads]].rst);
                                replaced=true;
                                break;
                            }
                        }
                    }
                    // else if(!ifreplaced_tac[curtaccode] && irop==IRload){//全局load的穿透问题，需要实现全局load的连续性
                    //     //由于stored的控制，可以精确控制该load是否失效
                    //     if(tacset.taccode[curtaccode].opd1.optype==OPvar){
                    //         int symbolads=tacset.taccode[curtaccode].opd1.data.symbolads;
                    //         if(symbolset.sets[symbolads].infor.var.ifglobal){//其实应该直接覆盖，全局变量的使用应该还是沿着支配树
                    //             while(gvn_tacset[tempads]){
                    //                 tempads=(tempads+1)%tacset.codenum;
                    //             }
                    //             gvn_tacset[tempads]=curtaccode;//存入新槽
                    //             fromblock[tempads]=curblockid;
                    //             // if(ifstored[gvn_tacset[tempads]]){//命中load并且这个load已经stored
                    //             //     gvn_tacset[tempads]=curtaccode;
                    //             //     fromblock[tempads]=curblockid;
                    //             //     ifstored[gvn_tacset[tempads]]=false;
                    //             // }
                    //             // else{
                    //             //     *endflag=1;
                    //             //     ifreplaced_tac[curtaccode]=true;
                    //             //     gvn_replace(cfg,tacset.taccode[curtaccode].rst,tacset.taccode[gvn_tacset[tempads]].rst);
                    //             // }
                    //         }
                    //     }
                    // }
                    // else if(irop==IRstore){//注意store的穿透
                    //     if(tacset.taccode[curtaccode].opd1.optype==OPvar){
                    //         int symbolads=tacset.taccode[curtaccode].opd1.data.symbolads;
                    //         if(symbolset.sets[symbolads].infor.var.ifglobal){
                    //             ifreplaced_tac[curtaccode]=false;
                    //             ifstored[gvn_tacset[tempads]]=true;
                    //         }
                    //     }
                    // }
                    // break;
                }
            }
            tempads=(tempads+1)%(tacset.codenum*2);
            if(check_index==tacset.codenum*2)break;//防止死循环
            check_index++;
            
        }
        if(!replaced && irop!=IRstore){
            while(gvn_tacset[tempads]){
                tempads=(tempads+1)%(tacset.codenum*2);
            }
        }
        if(gvn_tacset[tempads]==0 && irop!=IRstore){
            gvn_tacset[tempads]=curtaccode;
            fromblock[tempads]=curblockid;
        }
    }
}

void check_phi(CFG *cfg,int curblockid,Phiset *curphiset,int *endflag){
    int *hash_phi=(int*)calloc((curphiset->phinum)*2,sizeof(int));
    memset(hash_phi,-1,sizeof(int)*(curphiset->phinum)*2);
    Bblock *curblock=&(cfg->bblock[curblockid]);
    for(int i=0;i<curphiset->phinum;i++){
        phi *curphi=&(curphiset->phicode[i]);
        if(curphi->argset){//一般没有argset的常量已经在dce被删除了,现在计算该phi的哈希值
            int ads=0;
            for(int j=0;j<curblock->frontnum;j++)ads+=getvn(curphi->argset[j]);
            ads=(ads*0x9E3779B97F4A7C15ULL)%((curphiset->phinum)*2);
            if(hash_phi[ads]==-1)hash_phi[ads]=i;
            else{
                int flag=0;
                while(hash_phi[ads]!=-1){//先检查是否一致
                    int ifsame=0;
                    for(int j=0;j<curblock->frontnum;j++){
                        if(getvn(curphiset->phicode[hash_phi[ads]].argset[j])!=getvn(curphi->argset[j])){
                            ifsame=1;//意味着不一样
                            break;
                        }
                    }
                    if(ifsame)ads=(ads+1)%(curphiset->phinum);
                    else{
                        if(!ifreplaced_phi[curblockid][i]){
                            gvn_replace(cfg,curphi->phiid,curphiset->phicode[ads].phiid);
                            *endflag=1;
                            ifreplaced_phi[curblockid][i]=true;
                        }
                        flag=1;//意味着有一样的了，不需要插入
                        break;
                    }
                }
                if(!flag)hash_phi[ads]=i;
            }
        }
    }
    free(hash_phi);
}

// int gvn_ifnotsame(IRoperand opd1,IRoperand opd2){
//     if(opd1.optype!=opd2.optype)return 1;
//     if(opd1.optype==OPreg){
//         if(opd1.regid==opd2.regid && opd1.version==opd2.version)return 0;
//         else return 1;
//     }
//     else if(opd1.optype==OPconstint && opd2.optype==OPconstint)return !(opd1.data.constint==opd2.data.constint);
//     else if(opd1.optype==OPconstint && opd2.optype==OPconstfloat)return !(opd1.data.constint==opd2.data.constfloat);
//     else if(opd1.optype==OPconstfloat && opd2.optype==OPconstint)return !(opd1.data.constfloat==opd2.data.constint);
//     else if(opd1.optype==OPconstfloat&& opd2.optype==OPconstfloat)return !(opd1.data.constfloat==opd2.data.constfloat);
//     return 1;
// }

void funcall_analysis(CFG *cfg,int curblockid,int curtaccode,int which_fun){//用call向前收集参数
    if(ifreplaced_tac[curtaccode]){
        return;//替换过了就直接跳
    }
    IRoperand targetreg=tacset.taccode[curtaccode].rst;
    int argnum=0;
    IRoperand *temp=(IRoperand*)malloc(sizeof(IRoperand)*argstack[which_fun].nfparam);
    for(int i=curtaccode;i>=cfg->bblock[curblockid].startcode;i--){
        if(argnum==argstack[which_fun].nfparam)break;
        Tac *curtac=&(tacset.taccode[i]);
        if(curtac->irop==IRarg){
            temp[argnum++]=curtac->opd1;
        }
    }
    if(argnum==argstack[which_fun].nfparam){
        if(argstack[which_fun].size>=argstack[which_fun].volume){
            argstack[which_fun].volume+=10;
            argstack[which_fun].blockid=realloc(argstack[which_fun].blockid,sizeof(int)*argstack[which_fun].volume);
            argstack[which_fun].funcallrst=realloc(argstack[which_fun].funcallrst,sizeof(IRoperand)*argstack[which_fun].volume);
            argstack[which_fun].stack=realloc(argstack[which_fun].stack,sizeof(IRoperand**)*argstack[which_fun].volume);
        }
        int checkflag=0;
        for(int i=0;i<argstack[which_fun].size;i++){
            int flag=0;
            IRoperand *curstack=argstack[which_fun].stack[i];
            for(int j=0;j<argstack[which_fun].nfparam;j++){
                if(getvn(curstack[j])!=getvn(temp[j])){
                    flag=1;
                    break;
                }
            }
            if(!flag){//意味着找到了一条一模一样的,也就是第i条
                checkflag=1;
                if(gvn_ifadomb(gvn_dominfo,argstack[which_fun].blockid[i],curblockid)){//如果dom
                    gvn_replace(cfg,targetreg,argstack[which_fun].funcallrst[i]);
                    ifreplaced_tac[curtaccode]=true;
                }
            }
        }
        if(!checkflag){//没有找到，需要添加
            argstack[which_fun].stack[argstack[which_fun].size]=temp;
            argstack[which_fun].blockid[argstack[which_fun].size]=curblockid;
            argstack[which_fun].funcallrst[argstack[which_fun].size]=targetreg;
            argstack[which_fun].size++;//添加完毕
        }
        else{//找到了，但是替换过了
            free(temp);
        }
    }
    else free(temp);
}

void gvn_dfs(CFG *cfg,int curblockid,Bucket *curdomtree,bool *visited,int *endflag){
    visited[curblockid]=true;
    Bblock *curblock=&(cfg->bblock[curblockid]);
    Phiset *curphiset=&(curblock->phiset);
    check_phi(cfg,curblockid,curphiset,endflag);
    for(int i=curblock->startcode;i<=curblock->endcode;i++){
        Tac *curtac=&(tacset.taccode[i]);
        switch(curtac->irop){
            case IRadd:case IRmul:case IRsub:case IRdiv:case IRmod:case IRequal:case IRnequal:case IRmore:case IRless:
            case IRmequal:case IRlequal:
            check_tac(cfg,curblockid,i,curtac->irop,curtac->opd1,curtac->opd2,endflag);break;
            case IRads:
            if(curtac->opd2.optype==OPconstint && curtac->opd2.data.constint==0){
                if(!ifreplaced_tac[i]){
                    *endflag=1;
                    ifreplaced_tac[i]=true;
                    gvn_replace(cfg,curtac->rst,curtac->opd1);
                }
            }
            else check_tac(cfg,curblockid,i,curtac->irop,curtac->opd1,curtac->opd2,endflag);
            break;
            case IRmov:
            if(getvn(curtac->opd1)==getvn(curtac->rst)){
                if(!ifreplaced_tac[i]){
                    *endflag=1;
                    ifreplaced_tac[i]=true;
                    gvn_replace(cfg,curtac->rst,curtac->opd1);
                }
            }
            break;
            case IRload:
            // if(curtac->opd1.optype==OPvar){
            //     if(symbolset.sets[curtac->opd1.data.symbolads].type.ndim){
            //         check_tac(cfg,curblockid,i,curtac->irop,curtac->opd1,curtac->opd2,endflag);
            //     }
            //     else if(symbolset.sets[curtac->opd1.data.symbolads].infor.var.ifglobal){
            //         // gvnprintiropd(curtac->opd1);
            //         // gvnprintiropd(curtac->rst);
            //         // printf("enen\n");
            //         check_tac(cfg,curblockid,i,curtac->irop,curtac->opd1,curtac->opd2,endflag);
            //     }
            // }
            // else if(curtac->opd1.optype==OPreg){//数组地址
            //     check_tac(cfg,curblockid,i,curtac->irop,curtac->opd1,curtac->opd2,endflag);
            // }
            break;
            case IRstore:
            //check_tac(cfg,curblockid,i,curtac->irop,curtac->opd1,curtac->opd2,endflag);
            break;
            case IRcall://全局变量是load出来的，暂时不用担心
            int which_fun=-1;                                                         //首先，这里还不完善，你还要记住，要分析他是不是纯函数
            int funlabel=curtac->opd1.data.labelads;               //保守的说，如果cfg没有全局变量load就认为是纯的
            if(funlabel<0)break;//系统函数
            for(int j=0;j<roughbb.funcnum;j++){
                if(roughbb.funcsymbolset[j]->infor.func.funclabel==funlabel){
                    which_fun=j;
                    break;
                }
            }
            if(which_fun>-1){
                int flag=1;
                // if(roughbb.funcsymbolset[which_fun]->type.base==Svoid)break;//没有返回值，保守地认为是功能函数，直接跳
                if(pure_function_analysis[which_fun]){
                    for(int k=0;k<tacset.codenum*2;k++){
                        if(gvn_tacset[k]!=0){
                            Tac *temp=&(tacset.taccode[gvn_tacset[k]]);
                            if(temp->irop==IRload){
                                if(symbolset.sets[temp->opd1.data.symbolads].infor.var.ifglobal && !symbolset.sets[temp->opd1.data.symbolads].type.ndim){
                                    ifstored[gvn_tacset[k]]=true;
                                }
                            }
                        }
                    }
                    break;//没有返回值应该可以替换，主要是这个函数纯不纯，没有返回值就是纯功能函数
                }
                for(int pa=0;pa<roughbb.funcsymbolset[which_fun]->type.nfparam;pa++){
                    int ads=roughbb.funcsymbolset[which_fun]->infor.func.fparamset[pa];
                    if(symbolset.sets[ads].type.ndim){
                        flag=0;//数组不能传，因为会改变数组内容
                        break;
                    }
                }
                if(flag)funcall_analysis(cfg,curblockid,i,which_fun);
            }
            break;
            default:break;
        }
    }
    for(int i=0;i<curdomtree->pernum[curblockid];i++){
        int domed=curdomtree->bucket[curblockid][i];
        if(!visited[domed])gvn_dfs(cfg,domed,curdomtree,visited,endflag);
    }
}

void gvn_init(CFG *cfg,int cfgid,int vregsize,int localidx){
    gvn_vnset=(int**)malloc(sizeof(int*)*(vregsize+localidx));
        
    constset.volume=512;
    constset.constnum=0;
    constset.constvn=(int*)calloc(constset.volume,sizeof(int));
    constset.key=(__uint64_t*)malloc(sizeof(__uint64_t)*(constset.volume));

    gvn_dominfo.domin=(int*)calloc(cfg->blocknum,sizeof(int));
    gvn_dominfo.domout=(int*)calloc(cfg->blocknum,sizeof(int));

    ifstored=(bool*)calloc(tacset.codenum,sizeof(bool));
    int *visited=(int*)calloc(cfg->blocknum,sizeof(int));
    int index=0;
    gvn_dfsinfo(&index,visited,0,cfgid);//支配判断需要，先进后出原则
    free(visited);
    fromblock=(int*)calloc((tacset.codenum*2),sizeof(int));

    for(int j=0;j<vregsize+localidx;j++){
        gvn_vnset[j]=(int*)malloc(sizeof(int)*all_version_statistics[cfgid][j]);
        memset(gvn_vnset[j],0,sizeof(int)*all_version_statistics[cfgid][j]);
    }
    vnnum=1;
    for(int i=0;i<symbolset.symbolsize;i++){
        if(symbolset.ifused[i]){
            if(symbolset.sets[i].type.ifvar){
                symbolset.sets[i].vn=0;
            }
        }
    }

    gvn_tacset=(int*)calloc(tacset.codenum*2,sizeof(int));
    ifreplaced_tac=(bool*)calloc(tacset.codenum,sizeof(bool));
    ifreplaced_phi=(bool**)malloc(sizeof(bool*)*(cfg->blocknum));

    for(int j=0;j<cfg->blocknum;j++){
        ifreplaced_phi[j]=(bool*)calloc(cfg->bblock[j].phiset.phinum,sizeof(bool));
    }

    argstack=(Argstack*)malloc(sizeof(Argstack)*(roughbb.funcnum));
    for(int i=0;i<roughbb.funcnum;i++){
        argstack[i].volume=10;
        argstack[i].stack=(IRoperand**)malloc(sizeof(IRoperand*)*10);
        argstack[i].funcallrst=(IRoperand*)malloc(sizeof(IRoperand)*10);
        argstack[i].size=0;
        argstack[i].blockid=(int*)malloc(sizeof(int)*10);
        argstack[i].nfparam=roughbb.funcsymbolset[i]->type.nfparam;
    }

}

void gvn_free(CFG *cfg,int vregsize,int localidx){
    free(constset.key);
    free(constset.constvn);
    free(gvn_tacset);
    for(int j=0;j<vregsize+localidx;j++)free(gvn_vnset[j]);
    free(gvn_vnset);
    free(ifreplaced_tac);
    for(int j=0;j<cfg->blocknum;j++)free(ifreplaced_phi[j]);
    free(ifreplaced_phi);
    free(gvn_dominfo.domin);
    free(gvn_dominfo.domout);
    free(fromblock);
    free(ifstored);
    for(int i=0;i<roughbb.funcnum;i++){
        free(argstack[i].funcallrst);
        for(int j=0;j<argstack[i].size;j++)free(argstack[i].stack[j]);
        free(argstack[i].stack);
        free(argstack[i].blockid);
    }
    free(argstack);
}

void GVN(){
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        int vregsize=roughbb.funcsymbolset[i]->infor.func.vregnum;
        int localidx=roughbb.funcsymbolset[i]->infor.func.localnum;

        gvn_init(cfg,i,vregsize,localidx);

        for(int j=0;j<cfg->blocknum;j++){
            Bblock *curblock=&(cfg->bblock[j]);
            Phiset *curphiset=&(curblock->phiset);
            add_phivn(curphiset,curblock);
            add_opvn(curblock);
        }

        int endflag=1;
        while(endflag){
            endflag=0;
            for(int funid=0;funid<roughbb.funcnum;funid++){
                for(int tempsize=0;tempsize<argstack[funid].size;tempsize++){
                    free(argstack[funid].stack[tempsize]);
                }
                argstack[funid].size=0;
            }
            memset(gvn_tacset,0,sizeof(int)*tacset.codenum*2);
            memset(fromblock,0,sizeof(int)*tacset.codenum*2);
            memset(ifstored,0,sizeof(bool)*tacset.codenum);
            Bucket *curdomtree=alldomtree[i];
            bool *visited=(bool*)calloc(cfg->blocknum,sizeof(bool));
            gvn_dfs(cfg,0,curdomtree,visited,&endflag);
            free(visited);
        }

        gvn_free(cfg,vregsize,localidx);
    }
}
