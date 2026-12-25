#include "Basic_datastructure.h"

extern Tacset tacset;
extern Symbolset symbolset;
extern Roughbb roughbb;
extern Label label;

extern bool op_flag;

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

extern Vreg **all_vregset;

bool *ifuse_arg;

typedef struct{
    int frame_size;
    int *s_save_offset;
    int *fs_save_offset;
    bool ifra;
    int ra_offset;
    int fp_offset;
}Prologue;

extern Prologue **all_prologue;

char buf_reg[3][16];//缓冲区转盘，最多同时返回4个buf
int bufidx=0;

int flabelidx;

char *getreg(Vreg *vreg){
    char *buf=buf_reg[bufidx];
    bufidx=(bufidx+1)%3;
    if(vreg->regkind==s){
        int index=vreg->Reg.s;
        snprintf(buf,16,"s%d",index);
        return buf;
    }
    else if(vreg->regkind==t){
        int index=vreg->Reg.t;
        snprintf(buf,16,"t%d",index);
        return buf;
    }
    else if(vreg->regkind==a){
        snprintf(buf,16,"a%d",vreg->Reg.a);
        return buf;
    }
    else if(vreg->regkind==fs){
        int index=vreg->Reg.fs;
        snprintf(buf,16,"fs%d",index);
        return buf;
    }
    else if(vreg->regkind==ft){
        int index=vreg->Reg.ft;
        snprintf(buf,16,"ft%d",index);
        return buf;
    }
    else if(vreg->regkind==fa){
        int index=vreg->Reg.fa;
        snprintf(buf,16,"fa%d",index);
        return buf;
    }
    return "";
}

char* getop(FILE *file,IRoperand opd,int cfgid,char *target,char *buf){
    if(opd.optype==OPreg){
        Vreg *temp=&(all_vregset[cfgid][opd.regid]);
        if(temp->ifdead){
            return "x0";
        }
        if(temp->ifspill){
            if(temp->iffloat==0){
                if(temp->spill>=2048){
                    char buffer[8];
                    IRoperand tempopd;
                    tempopd.optype=OPconstint;
                    tempopd.data.constint=temp->spill;
                    char *index=getop(file,tempopd,cfgid,"t4",buffer);
                    fprintf(file,"\tadd t4, s0, %s\n",index);
                    fprintf(file,"\tld %s, 0(t4)\n",target);
                    snprintf(buf,8,"%s",target);
                    return buf;
                }
                else{
                    fprintf(file,"\taddi t4, s0, %d\n",temp->spill);
                    fprintf(file,"\tld %s, 0(t4)\n",target);
                    snprintf(buf,8,"%s",target);
                    return buf;
                }
            }
            else if(temp->iffloat==1){
                if(temp->spill>=2048){
                    char buffer[8];
                    IRoperand tempopd;
                    tempopd.optype=OPconstint;
                    tempopd.data.constint=temp->spill;
                    char *index=getop(file,tempopd,cfgid,"t4",buffer);
                    fprintf(file,"\tadd t4, s0, %s\n",index);
                    fprintf(file,"\tfld %s, 0(t4)\n",target);
                    snprintf(buf,8,"%s",target);
                    return buf;
                }
                else{
                    fprintf(file,"\taddi t4, s0, %d\n",temp->spill);
                    fprintf(file,"\tfld %s, 0(t4)\n",target);
                    snprintf(buf,8,"%s",target);
                    return buf;
                }
            }
        }
        else return getreg(temp);
    }
    else if(opd.optype==OPconstint){//浮点数手动加载，避免冲突
        fprintf(file,"\tli %s, %d\n",target,opd.data.constint);
        snprintf(buf,8,"%s",target);
        return buf;
    }
    else if(opd.optype==OPvar){
        Symbol *symbol=&(symbolset.sets[opd.data.symbolads]);
        if(symbol->infor.var.ifglobal){
            fprintf(file,"\tla %s, %s\n",target,symbol->symname);
            snprintf(buf,8,"%s",target);
            return buf;
        }
        else if(symbol->infor.var.ifglobal==false && !symbol->infor.var.isparam){
            if(symbol->infor.var.offset==0){
                snprintf(buf,8,"s0");
                return buf;
            }
            else{
                if(symbol->infor.var.offset>=2048){
                    char buffer[8];
                    IRoperand tempopd;
                    tempopd.optype=OPconstint;
                    tempopd.data.constint=symbol->infor.var.offset;
                    char *index=getop(file,tempopd,cfgid,"t4",buffer);
                    fprintf(file,"\tadd %s, s0, %s\n",target,index);
                    snprintf(buf,8,"%s",target);
                    return buf;
                }
                else{
                    fprintf(file,"\taddi %s, s0, %d\n",target,symbol->infor.var.offset);
                    snprintf(buf,8,"%s",target);
                }
                return buf;
            }
        }
        else if(symbol->infor.var.isparam){
            int vregid=symbol->infor.var.offset;
            Vreg *temp=&(all_vregset[cfgid][vregid]);
            if(temp->ifspill){
                if(temp->iffloat==0){
                    if(temp->spill>=2048){
                        char buffer[8];
                        IRoperand tempopd;
                        tempopd.optype=OPconstint;
                        tempopd.data.constint=temp->spill;
                        char *index=getop(file,tempopd,cfgid,"t6",buffer);
                        fprintf(file,"\tadd t6, s0, %s\n",index);
                        fprintf(file,"\tld %s, 0(t6)\n",target);
                        snprintf(buf,8,"%s",target);
                        return buf;
                    }
                    else{
                        fprintf(file,"\tld %s, %d(s0)\n",target,temp->spill);
                        snprintf(buf,8,"%s",target);
                        return buf;
                    }
                }
                else if(temp->iffloat==1){
                    if(temp->spill>=2048){
                        char buffer[8];
                        IRoperand tempopd;
                        tempopd.optype=OPconstint;
                        tempopd.data.constint=temp->spill;
                        char *index=getop(file,tempopd,cfgid,"t6",buffer);
                        fprintf(file,"\tadd t6, s0, %s\n",index);
                        fprintf(file,"\tfld %s, 0(t6)\n",target);
                        snprintf(buf,8,"%s",target);
                        return buf;
                    }
                    else{
                        fprintf(file,"\tfld %s, %d(s0)\n",target,temp->spill);
                        snprintf(buf,8,"%s",target);
                        return buf;
                    }
                }
            }
            else{
                return getreg(temp);
            }
        }
    }
    snprintf(buf,8,"%s",target);
    return buf;
}

char *getfop(FILE *file,IRoperand opd,int cfgid,char *target,char *tempt,char *buf){
    if(opd.optype==OPconstfloat){
        __uint32_t tempopd;
        float tempfloat=opd.data.constfloat;
        memcpy(&tempopd,&tempfloat,sizeof(tempopd));
        fprintf(file,"\tli %s, %u\n",tempt,tempopd);
        fprintf(file,"\tfmv.w.x %s, %s\n",target,tempt);
        snprintf(buf,8,"%s",target);
        return buf;
    }
    else if(opd.optype==OPreg && opd.regtype==regfloat){
        Vreg *temp=&(all_vregset[cfgid][opd.regid]);
        if(temp->ifdead){
            return "x0";
        }
        if(temp->ifspill){
            if(temp->iffloat==0){
                if(temp->spill>=2048){
                    char buffer[8];
                    IRoperand tempopd;
                    tempopd.optype=OPconstint;
                    tempopd.data.constint=temp->spill;
                    char *index=getop(file,tempopd,cfgid,"t4",buffer);
                    fprintf(file,"\tadd t4, s0, %s\n",index);
                    fprintf(file,"\tld %s, 0(t4)\n",tempt);
                    snprintf(buf,8,"%s",tempt);
                    return buf;
                }
                else{
                    fprintf(file,"\taddi t4, s0, %d\n",temp->spill);
                    fprintf(file,"\tld %s, 0(t4)\n",tempt);
                    snprintf(buf,8,"%s",tempt);
                    return buf;
                }
            }
            else if(temp->iffloat==1){
                if(temp->spill>=2048){
                    char buffer[8];
                    IRoperand tempopd;
                    tempopd.optype=OPconstint;
                    tempopd.data.constint=temp->spill;
                    char *index=getop(file,tempopd,cfgid,"t4",buffer);
                    fprintf(file,"\tadd t4, s0, %s\n",index);
                    fprintf(file,"\tfld %s, 0(t4)\n",target);
                    snprintf(buf,8,"%s",target);
                    return buf;
                }
                else{
                    fprintf(file,"\taddi t4, s0, %d\n",temp->spill);
                    fprintf(file,"\tfld %s, 0(t4)\n",target);
                    snprintf(buf,8,"%s",target);
                    return buf;
                }
            }
        }
        else return getreg(temp);
    }
    else if(opd.optype==OPconstint || (opd.optype==OPreg && opd.regtype==regint)){
        char intbuf[8];
        char *tempint=getop(file,opd,cfgid,tempt,intbuf);
        fprintf(file,"\tfcvt.s.w %s, %s\n",target,tempint);
        snprintf(buf,8,"%s",target);
        return buf;
    }
    else{
        char intbuf[8];
        char *tempint=getop(file,opd,cfgid,tempt,intbuf);
        fprintf(file,"\tfcvt.s.w %s, %s\n",target,tempint);
        snprintf(buf,8,"%s",target);
        return buf;
    }
}

void storerst(FILE *file,IRoperand rst,int cfgid,char *buf){//如果是从栈上操作，要记得存回栈上
    if (rst.optype!=OPreg)return;
    Vreg *temp=&(all_vregset[cfgid][rst.regid]);
    if(temp->ifdead)return;
    if(temp->ifspill){
        if(temp->iffloat==0){
            if(temp->spill>=2048){
                char buffer[8];
                IRoperand tempopd;
                tempopd.optype=OPconstint;
                tempopd.data.constint=temp->spill;
                char *temp_reg="t4";
                if (!strcmp(buf,"t4"))temp_reg="t6";
                else if(!strcmp(buf,"t6"))temp_reg="t4";
                char *index=getop(file,tempopd,cfgid,temp_reg,buffer);//t4的使用时安全的，一般运算用的都是s
                fprintf(file,"\tadd %s, s0, %s\n",index,index);
                fprintf(file,"\tsd %s, 0(%s)\n",buf,index);
            }
            else fprintf(file,"\tsd %s, %d(s0)\n",buf,temp->spill);
        }
        else if(temp->iffloat==1){
            if(temp->spill>=2048){
                char buffer[8];
                IRoperand tempopd;
                tempopd.optype=OPconstint;
                tempopd.data.constint=temp->spill;
                char *temp_reg="t4";
                if (!strcmp(buf,"t4"))temp_reg="t6";
                else if(!strcmp(buf,"t6"))temp_reg="t4";
                char *index=getop(file,tempopd,cfgid,temp_reg,buffer);
                fprintf(file,"\tadd %s, s0, %s\n",index,index);
                fprintf(file,"\tfsd %s, 0(%s)\n",buf,index);
            }
            else fprintf(file,"\tfsd %s, %d(s0)\n",buf,temp->spill);
        }
    }
}

char* getrst(FILE *file,IRoperand rst,int cfgid,char *buf){
    if(rst.optype!=OPreg){
        snprintf(buf,8,"t4");
        return buf;
    }
    Vreg *temp=&(all_vregset[cfgid][rst.regid]);
    if(temp->ifdead){
        snprintf(buf,8,"t4");
        return buf;
    }
    if(temp->ifspill){
        if(temp->iffloat==0)return "t4";
        else if(temp->iffloat==1)return "ft10";
    }
    else return getreg(temp);
}

void system_funlabel(int labelid,FILE *file,int curtaccode,Bblock *curblock,int cfgid){//运行时
    switch(labelid){
        case -1:{
            fprintf(file,"\tcall %s\n","getint");
            if(!all_vregset[cfgid][tacset.taccode[curtaccode].rst.regid].ifdead){
                char buf1[8];
                char *rst=getrst(file,tacset.taccode[curtaccode].rst,cfgid,buf1);
                fprintf(file,"\tmv %s, a0\n",rst);
                storerst(file,tacset.taccode[curtaccode].rst,cfgid,rst);
            }
            break;
        }
        case -2:{
            char buf1[8];
            fprintf(file,"\tcall %s\n","getch");
            char *rst=getrst(file,tacset.taccode[curtaccode].rst,cfgid,buf1);
            fprintf(file,"\tmv %s, a0\n",rst);
            storerst(file,tacset.taccode[curtaccode].rst,cfgid,rst);
            break;
        }
        case -3:{
            char buf1[8];
            fprintf(file,"\tcall %s\n","getfloat");
            if(!all_vregset[cfgid][tacset.taccode[curtaccode].rst.regid].ifdead){
                char *rst=getrst(file,tacset.taccode[curtaccode].rst,cfgid,buf1);
                fprintf(file,"\tfmv.s %s, fa0\n",rst);
                storerst(file,tacset.taccode[curtaccode].rst,cfgid,rst);
            }
            break;
        }
        case -4:{
            char buf1[8],buf2[8];
            for(int i=curtaccode;i>=curblock->startcode;i--){
                Tac *temp=&(tacset.taccode[i]);
                if(temp->irop==IRarg){
                    if(ifuse_arg[i])continue;
                    ifuse_arg[i]=true;
                    char *opd1=getop(file,temp->opd1,cfgid,"t6",buf1);
                    fprintf(file,"\tmv a0, %s\n",opd1);
                    break;
                }
            }
            fprintf(file,"\tcall %s\n","getarray");
            if(!all_vregset[cfgid][tacset.taccode[curtaccode].rst.regid].ifdead){
                char *rst=getrst(file,tacset.taccode[curtaccode].rst,cfgid,buf2);
                fprintf(file,"\tmv %s, a0\n",rst);
                storerst(file,tacset.taccode[curtaccode].rst,cfgid,rst);
            }
            break;
        }
        case -5:{
        char buf1[8],buf2[8];
        for(int i=curtaccode;i>=curblock->startcode;i--){
            Tac *temp=&(tacset.taccode[i]);
            if(temp->irop==IRarg){
                if(ifuse_arg[i])continue;
                ifuse_arg[i]=true;
                char *opd1=getop(file,temp->opd1,cfgid,"t6",buf1);
                fprintf(file,"\tmv a0, %s\n",opd1);
                break;
            }
        }
        fprintf(file,"\tcall %s\n","getfarray");
        if(!all_vregset[cfgid][tacset.taccode[curtaccode].rst.regid].ifdead){
            char *rst=getrst(file,tacset.taccode[curtaccode].rst,cfgid,buf2);
            fprintf(file,"\tmv %s, a0\n",rst);
            storerst(file,tacset.taccode[curtaccode].rst,cfgid,rst);
        }
        break;
    }
        case -6:{
        char buf1[8];
        for(int i=curtaccode;i>=curblock->startcode;i--){
            Tac *temp=&(tacset.taccode[i]);
            if(temp->irop==IRarg){
                if(ifuse_arg[i])continue;
                ifuse_arg[i]=true;
                if(temp->opd1.optype==OPconstint){
                    if(temp->opd1.data.constint>=-2048 && temp->opd1.data.constint<2048){
                            fprintf(file,"\tli a0, %d\n",temp->opd1.data.constint);
                        }
                    else{
                        char buf[8];
                        char *tempindex=getop(file,temp->opd1,cfgid,"t4",buf);
                        fprintf(file,"\tmv a0, %s\n",tempindex);
                    }
                }
                else if(temp->opd1.optype==OPreg && temp->opd1.regtype==regint){
                    char *opd1=getop(file,temp->opd1,cfgid,"t6",buf1);
                    fprintf(file,"\tmv a0, %s\n",opd1);
                }
                else if(temp->opd1.optype==OPconstfloat || (temp->opd1.optype==OPreg && temp->opd1.regtype==regfloat)){
                    char *opd1=getfop(file,temp->opd1,cfgid,"ft11","t6",buf1);
                    fprintf(file,"\tfcvt.w.s t6, %s, rtz\n",opd1);
                    fprintf(file,"\tmv a0, t6\n");
                }
                break;
            }
        }
        fprintf(file,"\tcall %s\n","putint");
        break;
    }
        case -7:{
            char buf1[8];
            for(int i=curtaccode;i>=curblock->startcode;i--){
                Tac *temp=&(tacset.taccode[i]);
                if(temp->irop==IRarg){
                    if(ifuse_arg[i])continue;
                    ifuse_arg[i]=true;
                    if(temp->opd1.optype==OPconstint){
                        if(temp->opd1.data.constint>=-2048 && temp->opd1.data.constint<2048){
                            fprintf(file,"\tli a0, %d\n",temp->opd1.data.constint);
                        }
                        else{
                            char buf[8];
                            char *tempindex=getop(file,temp->opd1,cfgid,"t4",buf);
                            fprintf(file,"\tmv a0, %s\n",tempindex);
                        }
                    }
                    else{
                        char *opd1=getop(file,temp->opd1,cfgid,"t6",buf1);
                        fprintf(file,"\tmv a0, %s\n",opd1);
                    }
                    break;
                }
            }
            fprintf(file,"\tcall %s\n","putch");
            break;
        }
        case -8:{
            char buf1[8];
            for(int i=curtaccode;i>=curblock->startcode;i--){
                Tac *temp=&(tacset.taccode[i]);
                if(temp->irop==IRarg){
                    if(ifuse_arg[i])continue;
                    ifuse_arg[i]=true;
                    char *opd1=getop(file,temp->opd1,cfgid,"ft12",buf1);
                    fprintf(file,"\tfmv.s fa0, %s\n",opd1);
                    break;
                }
            }
            fprintf(file,"\tcall %s\n","putfloat");
            break;
        }
        case -9:{
            int index=1;
            for(int i=curtaccode;i>=curblock->startcode;i--){
                if(index==-1)break;
                Tac *temp=&(tacset.taccode[i]);
                if(temp->irop==IRarg){
                    if(ifuse_arg[i])continue;
                    ifuse_arg[i]=true;
                    if(temp->opd1.optype==OPconstint){
                        if(temp->opd1.data.constint>=-2048 && temp->opd1.data.constint<2048){
                            fprintf(file,"\tli a%d, %d\n",index--,temp->opd1.data.constint);
                        }
                        else{
                            char buffer[8];
                            char *tempindex=getop(file,temp->opd1,cfgid,"t4",buffer);
                            fprintf(file,"\tmv a%d, %s\n",index--,tempindex);
                        }
                    }
                    else{
                        char buf1[8];
                        char *opd1=getop(file,temp->opd1,cfgid,"t6",buf1);
                        fprintf(file,"\tmv a%d, %s\n",index--,opd1);
                    }
                }
            }
            fprintf(file,"\tcall %s\n","putarray");
            break;
        }
        case -10:{
            int index=1;
            for(int i=curtaccode;i>=curblock->startcode;i--){
                if(index==-1)break;
                Tac *temp=&(tacset.taccode[i]);
                if(temp->irop==IRarg){
                    if(ifuse_arg[i])continue;
                    ifuse_arg[i]=true;
                    char buf1[8];
                    char *opd1=getop(file,temp->opd1,cfgid,"t6",buf1);
                    fprintf(file,"\tmv a%d, %s\n",index--,opd1);
                }
            }
            fprintf(file,"\tcall %s\n","putfarray");
            break;
        }
        case -11:
        fprintf(file,"\tcall _sysy_starttime\n");
        break;
        case -12:
        fprintf(file,"\tcall _sysy_stoptime\n");
        break;
    }
}

void emit_asm(FILE *file,Bblock *curblock,Tac *curtac,int cfgid,int curtaccode,int curblockid){
    switch(curtac->irop){
        case IRparam:{
            int index=curtac->opd1.data.constint;
            if(index<=7){
                char areg[20];
                Symbol *symbol=&(symbolset.sets[roughbb.funcsymbolset[cfgid]->infor.func.fparamset[index]]);
                if(symbol->type.base==Sint || symbol->type.ndim)snprintf(areg,20,"a%d",index);
                else if(symbol->type.base==Sfloat)snprintf(areg,20,"fa%d",index);
                if(curtac->rst.optype==OPreg){
                    Vreg *curreg=&(all_vregset[cfgid][curtac->rst.regid]);
                    if(curreg->ifdead)break;//死掉的直接跳
                    if(curreg->ifspill){
                        if(curreg->iffloat==0){
                            if(curreg->spill>=2048){
                                char buffer[8];
                                IRoperand tempopd;
                                tempopd.optype=OPconstint;
                                tempopd.data.constint=curreg->spill;
                                char *index=getop(file,tempopd,cfgid,"t4",buffer);//t4的使用时安全的，一般运算用的都是s
                                fprintf(file,"\tadd t4, s0, %s\n",index);
                                fprintf(file,"\tsd %s, 0(t4)\n",areg);
                            }
                            else{
                                fprintf(file,"\tsd %s, %d(s0)\n",areg,curreg->spill);
                            }
                        }
                        else if(curreg->iffloat==1){
                            if(curreg->spill>=2048){
                                char buffer[8];
                                IRoperand tempopd;
                                tempopd.optype=OPconstint;
                                tempopd.data.constint=curreg->spill;
                                char *index=getop(file,tempopd,cfgid,"t4",buffer);//t4的使用时安全的，一般运算用的都是s
                                fprintf(file,"\tadd t4, s0, %s\n",index);
                                fprintf(file,"\tfsd %s, 0(t4)\n",areg);
                            }
                            else{
                                fprintf(file,"\tfsd %s, %d(s0)\n",areg,curreg->spill);
                            }
                        }
                    }
                    else{
                        char *target=getreg(curreg);
                        if(target){
                            if(curreg->iffloat==0)fprintf(file,"\tmv %s, %s\n",target,areg);
                            else if(curreg->iffloat==1)fprintf(file,"\tfmv.s %s, %s\n",target,areg);
                        }
                    }
                }
            }
            else{//栈上找参数,此时序言已经发挥作用，sp已下沉，多余参数位置实际上在sp下沉之前，也就是说偏移量要加上framesize
                int offset=all_prologue[cfgid]->frame_size+8*(index-8);
                if(curtac->rst.optype==OPreg){
                    Vreg *curreg=&(all_vregset[cfgid][curtac->rst.regid]);
                    if(curreg->ifdead)break;
                    if(curreg->ifspill){
                        if(curreg->iffloat==0){
                            if(offset>=2048){
                                char buffer[8];
                                IRoperand tempopd;
                                tempopd.optype=OPconstint;
                                tempopd.data.constint=offset;
                                char *index=getop(file,tempopd,cfgid,"t4",buffer);
                                fprintf(file,"\tadd t4, s0, %s\n",index);
                                fprintf(file,"\tld t6, 0(t4)\n");
                            }
                            else fprintf(file,"\tld t6, %d(s0)\n",offset);
                            if(curreg->spill>=2048){
                                char buffer[8];
                                IRoperand tempopd;
                                tempopd.optype=OPconstint;
                                tempopd.data.constint=curreg->spill;
                                char *index=getop(file,tempopd,cfgid,"t4",buffer);
                                fprintf(file,"\tadd t4, s0, %s\n",index);
                                fprintf(file,"\tsd t6, 0(t4)\n");
                            }
                            else fprintf(file,"\tsd t6, %d(s0)\n",curreg->spill);
                        }
                        else if(curreg->iffloat==1){
                            if(offset>=2048){
                                char buffer[8];
                                IRoperand tempopd;
                                tempopd.optype=OPconstint;
                                tempopd.data.constint=offset;
                                char *index=getop(file,tempopd,cfgid,"t4",buffer);
                                fprintf(file,"\tadd t4, s0, %s\n",index);
                                fprintf(file,"\tfld ft11, 0(t4)\n");
                            }
                            else fprintf(file,"\tfld ft11, %d(s0)\n",offset);
                            if(curreg->spill>=2048){
                                char buffer[8];
                                IRoperand tempopd;
                                tempopd.optype=OPconstint;
                                tempopd.data.constint=curreg->spill;
                                char *index=getop(file,tempopd,cfgid,"t4",buffer);
                                fprintf(file,"\tadd t4, s0, %s\n",index);
                                fprintf(file,"\tfsd ft11, 0(t4)\n");
                            }
                            else fprintf(file,"\tfsd ft11, %d(s0)\n",curreg->spill);
                        }
                    }
                    else if(curreg->iffloat==0){
                        char *target=getreg(curreg);
                        if(target){
                            if(offset>=2048){
                                char buffer[8];
                                IRoperand tempopd;
                                tempopd.optype=OPconstint;
                                tempopd.data.constint=offset;
                                char *index=getop(file,tempopd,cfgid,"t4",buffer);
                                fprintf(file,"\tadd t4, s0, %s\n",index);
                                fprintf(file,"\tld %s, 0(t4)\n",target);
                            }
                            else fprintf(file,"\tld %s, %d(s0)\n",target,offset);//从栈上加载
                        }
                    }
                    else if(curreg->iffloat==1){
                        char *target=getreg(curreg);
                        if(target){
                            if(offset>=2048){
                                char buffer[8];
                                IRoperand tempopd;
                                tempopd.optype=OPconstint;
                                tempopd.data.constint=offset;
                                char *index=getop(file,tempopd,cfgid,"t4",buffer);
                                fprintf(file,"\tadd t4, s0, %s\n",index);
                                fprintf(file,"\tfld %s, 0(t4)\n",target);
                            }
                            else fprintf(file,"\tfld %s, %d(s0)\n",target,offset);//从栈上加载
                        }
                    }
                }
            }
        }
        break;
        case IRgoto:{
            int glabel=curtac->opd1.data.labelads;
            int t=0;
            for(int i=0;i<roughbb.funcsymbolset[cfgid]->infor.func.funcfg->blocknum;i++){
                if(roughbb.funcsymbolset[cfgid]->infor.func.funcfg->bblock[i].blocklabel==curtac->opd1.data.labelads)t=1;
            }
            if(t)fprintf(file,"\tj %s.L%d\n",roughbb.funcsymbolset[cfgid]->symname,glabel);
            else fprintf(file,"\tj %s.Lepilogue%d\n",roughbb.funcsymbolset[cfgid]->symname,cfgid);
        }
        break;

        case IRbr:{
            char buf[8];
            char *target=getop(file,curtac->rst,cfgid,"t6",buf);//现在把t6省出来当临时寄存器,一个运算最多需要两个临时寄存器
            int t1=0,t2=0;
            for(int i=0;i<roughbb.funcsymbolset[cfgid]->infor.func.funcfg->blocknum;i++){
                if(roughbb.funcsymbolset[cfgid]->infor.func.funcfg->bblock[i].blocklabel==curtac->opd2.data.labelads)t2=1;
                if(roughbb.funcsymbolset[cfgid]->infor.func.funcfg->bblock[i].blocklabel==curtac->opd1.data.labelads)t1=1;
            }
            if(t2)fprintf(file,"\tbeqz %s, %s.L%d\n",target,roughbb.funcsymbolset[cfgid]->symname,curtac->opd2.data.labelads);
            else fprintf(file,"\tbeqz %s, %s.Lepilogue%d\n",target,roughbb.funcsymbolset[cfgid]->symname,cfgid);
            if(t1)fprintf(file,"\tj %s.L%d\n",roughbb.funcsymbolset[cfgid]->symname,curtac->opd1.data.labelads);
            else fprintf(file,"\tj %s.Lepilogue%d\n",roughbb.funcsymbolset[cfgid]->symname,cfgid);
            break;
        }

        case IRadd:{
            if(curtac->opd1.optype==OPreg && curtac->opd2.optype==OPreg && curtac->opd1.regtype==regint && curtac->opd2.regtype==regint){
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\taddw %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
            else if(curtac->opd1.optype==OPconstint && curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint){//常量传播不会让两个都是常数的情况出现
                char buf2[8],buf3[8];
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);
                if(curtac->opd1.data.constint>=-2048 && curtac->opd1.data.constint<2048){
                    fprintf(file,"\taddiw %s, %s, %d\n",rst,opd2,curtac->opd1.data.constint);
                }
                else{
                    fprintf(file,"\tli t5, %d\n",curtac->opd1.data.constint);
                    fprintf(file,"\taddw %s, %s, t5\n",rst,opd2);
                }
                storerst(file,curtac->rst,cfgid,rst);
            }
            else if(curtac->opd2.optype==OPconstint && curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint){
                if(curtac->rst.regtype==regint){
                    char buf1[8],buf3[8];
                    char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *rst=getrst(file,curtac->rst,cfgid,buf3);
                    if(curtac->opd2.data.constint>=-2048 && curtac->opd2.data.constint<2048){
                        fprintf(file,"\taddiw %s, %s, %d\n",rst,opd1,curtac->opd2.data.constint);
                    }
                    else{
                        fprintf(file,"\tli t5, %d\n",curtac->opd2.data.constint);
                        fprintf(file,"\taddw %s, %s, t5\n",rst,opd1);
                    }
                    storerst(file,curtac->rst,cfgid,rst);
                }
                else if(curtac->rst.regtype==regfloat){
                    char buf1[8],buf2[8],buf3[8];
                    char *opd1=getfop(file,curtac->opd1,cfgid,"ft11","t6",buf1);
                    char *opd2=getfop(file,curtac->opd2,cfgid,"ft10","t5",buf2);
                    char *rst=getrst(file,curtac->rst,cfgid,buf3);
                    fprintf(file,"\tfadd.s %s, %s, %s\n",rst,opd1,opd2);
                    storerst(file,curtac->rst,cfgid,rst);
                }
            }
            else if(curtac->opd1.optype==OPconstint && curtac->opd2.optype==OPconstint){
                char buf[8];
                char *rst=getrst(file,curtac->rst,cfgid,buf);
                if(curtac->opd1.data.constint>=-2048 && curtac->opd1.data.constint<2048 && 
                   curtac->opd2.data.constint>=-2048 && curtac->opd2.data.constint<2048){
                    char buf1[1];
                    char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    fprintf(file,"\taddiw %s, %s, %d\n",rst,opd1,curtac->opd2.data.constint);
                   }
                else if(curtac->opd1.data.constint>=-2048 && curtac->opd1.data.constint<2048){
                    char buf1[1];
                    char *opd2=getop(file,curtac->opd2,cfgid,"t6",buf1);
                    fprintf(file,"\taddw %s, %s, %d\n",rst,opd2,curtac->opd1.data.constint);
                }
                else if(curtac->opd2.data.constint>=-2048 && curtac->opd2.data.constint<2048){
                    char buf1[1];
                    char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    fprintf(file,"\taddw %s, %s, %d\n",rst,opd1,curtac->opd2.data.constint);
                }
                else{
                    char buf1[8],buf2[8];
                    char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                    fprintf(file,"\taddw %s, %s, %s\n",rst,opd1,opd2);
                }
                storerst(file,curtac->rst,cfgid,rst);
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tfadd.s %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
            break;
        }

        case IRsub:{
            if((curtac->opd1.optype==OPconstint || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint))
            && (curtac->opd2.optype==OPconstint || (curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint))){
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tsubw %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tfsub.s %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
        break;
        }

        case IRdiv:{
            if((curtac->opd1.optype==OPconstint || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint))
            && (curtac->opd2.optype==OPconstint || (curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint))){
                int divisor=0;
                if(curtac->opd2.optype==OPconstint){
                    divisor=curtac->opd2.data.constint;
                }
                int abs_div=divisor<0?-divisor:divisor;
                if(abs_div>1&&(abs_div&(abs_div-1))==0){
                    int shift=0,temp=abs_div;
                    while(temp>1){temp>>=1;shift++;}
                    char buf1[8],buf2[8],buf3[8];
                    char *dividend=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *rst=getrst(file,curtac->rst,cfgid,buf2);
                    int mask=(1<<shift)-1;
                    fprintf(file,"\tli %s, %d\n","t5",mask);
                    fprintf(file,"\tsraiw %s, %s, 31\n", "t4",dividend);
                    fprintf(file,"\tand t4, t4, t5\n");
                    fprintf(file,"\taddw %s, %s, %s\n",rst,dividend,"t4");
                    fprintf(file,"\tsraiw %s, %s, %d\n",rst,rst,shift);
                    if(divisor<0){
                        fprintf(file,"\tneg %s, %s\n",rst,rst);
                    }
                    storerst(file,curtac->rst,cfgid,rst);
                    break;
                }
                else if(abs_div==3){
                    char buf1[8],buf2[8];
                    char *dividend=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *rst=getrst(file,curtac->rst,cfgid,buf2);
                    fprintf(file,"\tli t4, 0x55555556\n");      
                    fprintf(file,"\taddiw t5, %s, 0\n",dividend); 
                    fprintf(file,"\tmul t5, t5, t4\n");    
                    fprintf(file,"\tsrai t5, t5, 32\n");    
                    fprintf(file,"\tslti t4, %s, 0\n",dividend); 
                    fprintf(file,"\taddw t5, t5, t4\n");   
                    if(divisor<0)fprintf(file,"\tnegw %s, t5\n",rst);
                    else fprintf(file,"\tmv %s, t5\n",rst);
                    storerst(file,curtac->rst,cfgid,rst);
                    break; 
                }
                else if(abs_div==5){
                    char buf1[8],buf2[8];
                    char *dividend=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *rst=getrst(file,curtac->rst,cfgid,buf2);
                    fprintf(file,"\tli t4, 0x66666667\n");   
                    fprintf(file,"\taddiw t5, %s, 0\n",dividend);
                    fprintf(file,"\tmul t5, t5, t4\n");
                    fprintf(file,"\tsrai t5, t5, 32\n");
                    fprintf(file,"\tslti t4, %s, 0\n",dividend);
                    fprintf(file,"\taddw t5, t5, t4\n");
                    fprintf(file,"\tsraiw t5, t5, 1\n");    
                    if(divisor<0)fprintf(file,"\tnegw %s, t5\n",rst);
                    else fprintf(file,"\tmv %s, t5\n",rst);
                    storerst(file,curtac->rst,cfgid,rst);
                    break;
                }
                {
                    char buf1[8],buf2[8],buf3[8];
                    char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                    char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                    fprintf(file,"\tdivw %s, %s, %s\n",rst,opd1,opd2);
                    storerst(file,curtac->rst,cfgid,rst);
                }
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tfdiv.s %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
        break;
        }

        case IRmul:{
            if((curtac->opd1.optype==OPconstint || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint))
            && (curtac->opd2.optype==OPconstint || (curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint))){
                int const_val=0,var_side=0; 
                if(curtac->opd1.optype==OPconstint){
                    const_val=curtac->opd1.data.constint;
                    var_side=1;
                }
                else if(curtac->opd2.optype==OPconstint){
                    const_val=curtac->opd2.data.constint;
                    var_side=2;
                }
                char buf1[8],buf2[8];
                if(var_side!=0){
                    if(const_val==0){
                        char *rst=getrst(file,curtac->rst,cfgid,buf1);
                        fprintf(file,"\tli %s, 0\n",rst);
                        storerst(file,curtac->rst,cfgid,rst);
                        break;
                    }
                    if(const_val==1){
                        char *var_reg=(var_side==1)?getop(file,curtac->opd2,cfgid,"t5",buf1):getop(file,curtac->opd1,cfgid,"t5",buf1);
                        char *rst=getrst(file,curtac->rst,cfgid,buf2);
                        fprintf(file,"\tmv %s, %s\n",rst,var_reg);
                        storerst(file,curtac->rst,cfgid,rst);
                        break;
                    }
                    if(const_val>0 && (const_val&(const_val-1))==0){
                        int shift=0,temp=const_val;
                        while(temp>1){
                            temp>>=1;
                            shift++;
                        }
                        char *var_reg=(var_side==1)?getop(file,curtac->opd2,cfgid,"t5",buf1):getop(file,curtac->opd1,cfgid,"t5",buf1);
                        char *rst=getrst(file,curtac->rst,cfgid,buf2);
                        fprintf(file,"\tslliw %s, %s, %d\n",rst,var_reg,shift);
                        storerst(file,curtac->rst,cfgid,rst);
                        break;
                    }
                    if(const_val>1 && ((const_val-1)&(const_val-2))==0){
                        int shift=0,temp=const_val-1;
                        while(temp>1){
                            temp>>=1;
                            shift++;
                        }
                        char *var_reg=(var_side==1)?getop(file,curtac->opd2,cfgid,"t5",buf1):getop(file,curtac->opd1,cfgid,"t5",buf1);
                        char *rst=getrst(file,curtac->rst,cfgid,buf2);
                        fprintf(file,"\tslliw t4, %s, %d\n",var_reg,shift);
                        fprintf(file,"\taddw %s, %s, t4\n",rst,var_reg);
                        storerst(file,curtac->rst,cfgid,rst);
                        break;
                    }
                    if(const_val>1 && ((const_val+1)&const_val)==0){
                        int shift=0,temp=const_val+1;
                        while(temp>1){
                            temp>>=1;
                            shift++;
                        }
                        char *var_reg=(var_side==1)?getop(file,curtac->opd2,cfgid,"t5",buf1):getop(file,curtac->opd1,cfgid,"t5",buf1);
                        char *rst=getrst(file,curtac->rst,cfgid,buf2);
                        fprintf(file,"\tslliw t4, %s, %d\n",var_reg,shift);
                        fprintf(file,"\tsubw %s, t4, %s\n",rst,var_reg);
                        storerst(file,curtac->rst,cfgid,rst);
                        break;
                    }
                    if(const_val<0 && ((-const_val)&(const_val))==0){ 
                    }
                }
                {
                    char buf1[8],buf2[8],buf3[8];
                    char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                    char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                    fprintf(file,"\tmulw %s, %s, %s\n",rst,opd1,opd2);
                    storerst(file,curtac->rst,cfgid,rst);
                }
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tfmul.s %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
        break;
        }

        case IRmod:{//仅有整数
            if(curtac->opd2.optype==OPconstint){
                int divisor=curtac->opd2.data.constint;
                if(divisor>0 && (divisor&(divisor-1))==0){
                    int k=0,temp=divisor;
                    while(temp>1){
                        temp>>=1;
                        k++;
                    }
                    int mask=divisor-1;
                    char buf1[8],buf2[8];
                    char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *rst=getrst(file,curtac->rst,cfgid,buf2);
                    bool ifnotsame=strcmp(rst,opd1);//一样意味着并没有使用到t6
                    if(mask<2048)
                        if(ifnotsame)fprintf(file,"\tandi %s, %s, %d\n",rst,opd1,mask);
                        else{
                            fprintf(file,"\tmv t6, %s\n",opd1);
                            fprintf(file,"\tandi %s, t6, %d\n",rst,mask);
                        }
                    else{
                        fprintf(file,"\tli t5, %d\n",mask);
                        if(ifnotsame)fprintf(file,"\tand %s, %s, t5\n",rst,opd1);
                        else{
                            fprintf(file,"\tmv t6, %s\n",opd1);
                            fprintf(file,"\tand %s, t6, t5\n",rst);
                        }
                    }
                    if(ifnotsame)fprintf(file,"\tbgez %s, 1f\n",opd1);
                    else fprintf(file,"\tbgez t6, 1f\n");
                    fprintf(file,"\tbeqz %s, 1f\n",rst);
                    if(divisor<=2048)
                        fprintf(file,"\taddiw %s, %s, -%d\n",rst,rst,divisor);
                    else{
                        fprintf(file,"\tli t5, -%d\n",divisor);
                        fprintf(file,"\taddw %s, %s, t5\n",rst,rst);
                    }
                    fprintf(file,"1:\n");
                    storerst(file,curtac->rst,cfgid,rst);
                    break;
                }
                else if(divisor>0 && ((divisor+1)&divisor)==0 && divisor>=65535){
                    int k=0,temp=divisor+1;
                    while(temp>1){
                        temp>>=1;
                        k++;
                    }
                    char buf1[8],buf2[8];
                    char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *rst=getrst(file,curtac->rst,cfgid,buf2);
                    int label_fast=flabelidx++;
                    int label_done=flabelidx++;
                    fprintf(file,"\tli t5, %d\n",divisor); 
                    fprintf(file,"\tbltz %s, .L_remw_%d\n",opd1,label_fast);     
                    fprintf(file,"\tand %s, %s, t5\n",rst,opd1);  
                    fprintf(file,"\tsrliw t4, %s, %d\n",opd1,k);  
                    fprintf(file,"\taddw %s, %s, t4\n",rst,rst);  
                    fprintf(file,"\tsltu t4, %s, t5\n",rst);    
                    fprintf(file,"\taddi t4, t4, -1\n");     
                    fprintf(file,"\tand t4, t4, t5\n");       
                    fprintf(file,"\tsubw %s, %s, t4\n",rst,rst);   
                    fprintf(file,"\tj .L_rem_done_%d\n",label_done);
                    fprintf(file,".L_remw_%d:\n",label_fast);
                    fprintf(file,"\tremw %s, %s, t5\n",rst,opd1);
                    fprintf(file,".L_rem_done_%d:\n",label_done);
                    storerst(file,curtac->rst,cfgid,rst);
                    break;
                } 
            }
            {
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tremw %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
        break;
        }

        case IRequal:{
            if((curtac->opd1.optype==OPconstint || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint))
            && (curtac->opd2.optype==OPconstint || (curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint))){
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tsubw %s, %s, %s\n",rst,opd1,opd2);
                fprintf(file,"\tseqz %s, %s\n",rst,rst);
                storerst(file,curtac->rst,cfgid,rst);
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tfeq.s %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
        break;
        }

        case IRnequal:{
            if((curtac->opd1.optype==OPconstint || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint))
            && (curtac->opd2.optype==OPconstint || (curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint))){
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tsubw %s, %s, %s\n",rst,opd1,opd2);
                fprintf(file,"\tsnez %s, %s\n",rst,rst);
                storerst(file,curtac->rst,cfgid,rst);
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tfeq.s %s, %s, %s\n",rst,opd1,opd2);
                fprintf(file,"\txori %s, %s, 1\n",rst,rst);
                storerst(file,curtac->rst,cfgid,rst);
            }
        break;
        }

        case IRless:{
            if((curtac->opd1.optype==OPconstint || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint))
            && (curtac->opd2.optype==OPconstint || (curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint))){
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tslt %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tflt.s %s, %s, %s\n",rst,opd1,opd2);
                storerst(file,curtac->rst,cfgid,rst);
            }
        break;
        }

        case IRmore:{
            if((curtac->opd1.optype==OPconstint || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint))
            && (curtac->opd2.optype==OPconstint || (curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint))){
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tslt %s, %s, %s\n",rst,opd2,opd1);
                storerst(file,curtac->rst,cfgid,rst);
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tflt.s %s, %s, %s\n",rst,opd2,opd1);
                storerst(file,curtac->rst,cfgid,rst);
            }
        break;
        }

        case IRlequal:{
            if((curtac->opd1.optype==OPconstint || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint))
            && (curtac->opd2.optype==OPconstint || (curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint))){
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tslt %s, %s, %s\n",rst,opd2,opd1);
                fprintf(file,"\txori %s, %s, 1\n",rst,rst);
                storerst(file,curtac->rst,cfgid,rst);
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tflt.s %s, %s, %s\n",rst,opd2,opd1);
                fprintf(file,"\txori %s, %s, 1\n",rst,rst);
                storerst(file,curtac->rst,cfgid,rst);
            }
        break;
        }

        case IRmequal:{
            if((curtac->opd1.optype==OPconstint || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint))
            && (curtac->opd2.optype==OPconstint || (curtac->opd2.optype==OPreg && curtac->opd2.regtype==regint))){
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *opd2=getop(file,curtac->opd2,cfgid,"t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tslt %s, %s, %s\n",rst,opd1,opd2);
                fprintf(file,"\txori %s, %s, 1\n",rst,rst);
                storerst(file,curtac->rst,cfgid,rst);
            }
            else{
                char buf1[8],buf2[8],buf3[8];
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t6",buf1);
                char *opd2=getfop(file,curtac->opd2,cfgid,"ft11","t5",buf2);
                char *rst=getrst(file,curtac->rst,cfgid,buf3);//不会使用临时
                fprintf(file,"\tflt.s %s, %s, %s\n",rst,opd1,opd2);
                fprintf(file,"\txori %s, %s, 1\n",rst,rst);
                storerst(file,curtac->rst,cfgid,rst);
            }
            break;
        }

        case IRmov:{
            char buf1[8],buf2[8];
            char *rst=getrst(file,curtac->rst,cfgid,buf1);
            bool ifrstfloat=curtac->rst.regtype==regfloat;
            bool ifopd1float=curtac->opd1.optype==OPconstfloat || (curtac->opd1.optype==OPreg && curtac->opd1.regtype==regfloat);
            if(ifrstfloat && ifopd1float){
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft11","t5",buf1);
                fprintf(file,"\tfmv.s %s, %s\n",rst,opd1);
            }
            else if(ifrstfloat){
                char *opd1=getop(file,curtac->opd1,cfgid,"t5",buf1);
                fprintf(file,"\tfcvt.s.w %s, %s\n",rst,opd1);
            }
            else if(ifopd1float){
                char *opd1=getfop(file,curtac->opd1,cfgid,"ft11","t5",buf1);
                fprintf(file,"\tfcvt.w.s %s, %s, rtz\n",rst,opd1);//舍弃0
            }
            else{
                if(curtac->opd1.optype==OPconstint){
                    fprintf(file,"\tli %s, %d\n",rst,curtac->opd1.data.constint);
                }
                else if(curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint){
                    char *opd1=getop(file,curtac->opd1,cfgid,"t5",buf2);
                    fprintf(file,"\tmv %s, %s\n",rst,opd1);
                }
                else if(curtac->opd1.optype==OPconstfloat){
                    __uint32_t tempopd1=(__uint32_t)(curtac->opd1.data.constfloat);
                    fprintf(file,"\tli t5, %u\n",tempopd1);
                    fprintf(file,"\tfmv.w.x %s, t5\n",rst);
                }
                else if(curtac->opd1.optype==OPreg){
                    char *opd1=getfop(file,curtac->opd1,cfgid,"ft10","t5",buf2);
                    fprintf(file,"\tfmv.s %s, %s\n",rst,opd1);
                }
            }
            storerst(file,curtac->rst,cfgid,rst);
            break;
        }

        case IRcall:{
            int funlabel=curtac->opd1.data.labelads;
            int funcfgid=-1;
            char *funname;
            if(funlabel>-1){
                int argnum=0;
                for(int i=0;i<roughbb.funcnum;i++){
                    if(roughbb.funcsymbolset[i]->infor.func.funclabel==funlabel){
                        argnum=roughbb.funcsymbolset[i]->type.nfparam;
                        funcfgid=i;
                        funname=roughbb.funcsymbolset[i]->symname;
                        break;
                    }
                }
                Tac **args=(Tac**)malloc(sizeof(Tac*)*argnum);//溢出变量现场分配栈帧，不要写到序言里，这样也保持了原来寄存器分配的活性
                int curarg=0;
                for(int i=curtaccode-1;i>=curblock->startcode;i--){
                    if(curarg==argnum)break;
                    if(ifuse_arg[i])continue;//使用过的直接跳
                    Tac *temp=&(tacset.taccode[i]);
                    if(temp->irop==IRarg) {
                        ifuse_arg[i]=true;
                        args[curarg++]=temp;
                    }
                }
                int temp_size=(argnum>8)?argnum-8:0;
                temp_size*=8;
                temp_size=(temp_size+15) & ~15;
                if(temp_size){
                    if(-temp_size>=-2048){
                        fprintf(file,"\taddi sp, sp, -%d\n",temp_size);
                    }
                    else{
                        fprintf(file,"\tli t6, -%d\n",temp_size);
                        fprintf(file,"\tadd sp, sp, t6\n");
                    }
                }
                for(int i=curarg-1;i>=0;i--){
                    Tac *temp=args[i];
                    int argidx=curarg-1-i;
                    Symbol symbol=symbolset.sets[roughbb.funcsymbolset[funcfgid]->infor.func.fparamset[argidx]];
                    bool iffloat=(symbol.type.base==Sfloat && !symbol.type.ndim);
                    if(argidx<=7){
                        if(!iffloat){
                            bool ifopdint=(temp->opd1.optype==OPconstint || (temp->opd1.optype==OPreg && temp->opd1.regtype==regint) || 
                            (temp->opd1.optype==OPvar && symbolset.sets[temp->opd1.data.symbolads].type.ndim));
                            if(ifopdint){
                                char areg[16];
                                snprintf(areg,16,"a%d",argidx);
                                char buf[8];
                                char *opd1=getop(file,temp->opd1,cfgid,"t6",buf);
                                fprintf(file, "\tmv %s, %s\n",areg,opd1);
                            }
                            else{
                                char areg[16];
                                snprintf(areg,16,"a%d",argidx);
                                char buf[8];
                                char *opd1=getfop(file,temp->opd1,cfgid,"ft11","t6",buf);
                                fprintf(file,"\tfcvt.w.s t6, %s, rtz\n",opd1);
                                fprintf(file, "\tmv %s, t6\n",areg);
                            }
                        }
                        else{
                            bool ifopdfloat=(temp->opd1.optype==OPconstfloat || (temp->opd1.optype==OPreg && temp->opd1.regtype==regfloat));
                            if(ifopdfloat){
                                char areg[20];
                                snprintf(areg,20,"fa%d",argidx);
                                char buf[8];
                                char *opd1=getfop(file,temp->opd1,cfgid,"ft11","t6",buf);
                                fprintf(file,"\tfmv.s %s, %s\n",areg,opd1);
                            }
                            else{
                                char areg[20];
                                snprintf(areg,20,"fa%d",argidx);
                                char buf[8];
                                char *opd1=getop(file,temp->opd1,cfgid,"t6",buf);
                                fprintf(file,"\tfcvt.s.w ft11, %s\n",opd1);
                                fprintf(file,"\tfmv.s %s, ft11\n",areg);
                            }
                        }
                    }
                    else{//栈传参,此时栈帧已经移动，偏移标准还是sp
                        int offset=(argidx-8)*8;
                        char buf[8];
                        if(!iffloat){
                            bool ifopdint=(temp->opd1.optype==OPconstint || (temp->opd1.optype==OPreg && temp->opd1.regtype==regint) || 
                            (temp->opd1.optype==OPvar && symbolset.sets[temp->opd1.data.symbolads].type.ndim));
                            if(ifopdint){
                                char *opd1=getop(file,temp->opd1,cfgid,"t6",buf);
                                if(offset>=2048){
                                    char buffer[8];
                                    IRoperand tempopd;
                                    tempopd.optype=OPconstint;
                                    tempopd.data.constint=offset;
                                    char *index=getop(file,tempopd,cfgid,"t4",buffer);
                                    fprintf(file,"\tadd t4, sp, %s\n",index);
                                    fprintf(file,"\tsd %s, 0(t4)\n",opd1);
                                }
                                else fprintf(file,"\tsd %s, %d(sp)\n",opd1,offset);
                            }
                            else{
                                char *opd1=getfop(file,temp->opd1,cfgid,"ft11","t6",buf);
                                if(offset>=2048){
                                    char buffer[8];
                                    IRoperand tempopd;
                                    tempopd.optype=OPconstint;
                                    tempopd.data.constint=offset;
                                    char *index=getop(file,tempopd,cfgid,"t4",buffer);
                                    fprintf(file,"\tadd t4, sp, %s\n",index);
                                    fprintf(file,"\tfsd %s, 0(t4)\n",opd1);
                                }
                                else fprintf(file,"\tfsd %s, %d(sp)\n",opd1,offset);
                            }
                        }
                        else{
                            char *opd1=getfop(file,temp->opd1,cfgid,"ft11","t6",buf);
                            if(offset>=2048){
                                char buffer[8];
                                IRoperand tempopd;
                                tempopd.optype=OPconstint;
                                tempopd.data.constint=offset;
                                char *index=getop(file,tempopd,cfgid,"t4",buffer);
                                fprintf(file,"\tadd t4, sp, %s\n",index);
                                fprintf(file,"\tfsd %s, 0(t4)\n",opd1);
                            }
                            else fprintf(file,"\tfsd %s, %d(sp)\n",opd1,offset);
                        }
                    }
                }

                fprintf(file,"\tcall %s\n",funname);

                if(temp_size){
                    if(temp_size<2048){
                        fprintf(file,"\taddi sp, sp, %d\n",temp_size);
                    }
                    else{
                        fprintf(file,"\tli t6, %d\n",temp_size);
                        fprintf(file,"\tadd sp, sp, t6\n");
                    }
                }
                if(curtac->rst.optype==OPreg && !all_vregset[cfgid][curtac->rst.regid].ifdead){
                    char buf[8];
                    char *rst=getrst(file,curtac->rst,cfgid,buf);
                    if(curtac->rst.regtype==regint)fprintf(file, "\tmv %s, a0\n",rst);
                    else if(curtac->rst.regtype==regfloat)fprintf(file,"\tfmv.s %s, fa0\n",rst);
                    storerst(file,curtac->rst,cfgid,rst);
                }
                free(args);
            }
            else{
                system_funlabel(funlabel,file,curtaccode,curblock,cfgid);
            }
            break;
        }

        case IRload:{
            if(curtac->opd1.optype==OPvar){
                Symbol *symbol=&(symbolset.sets[curtac->opd1.data.symbolads]);
                if(symbol->infor.var.isparam && symbol->type.ndim){
                    char buf1[8],buf2[8];
                    char *val=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *rst=getrst(file,curtac->rst,cfgid,buf2);
                    fprintf(file,"\tmv %s, %s\n",rst,val);
                    storerst(file,curtac->rst,cfgid,rst);
                }
                else if(symbol->type.base==Sint){
                    char buf1[8],buf2[8];
                    char *addr=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *rst=getrst(file,curtac->rst,cfgid,buf2);
                    fprintf(file, "\tlw %s, 0(%s)\n",rst,addr);
                    storerst(file,curtac->rst,cfgid,rst);
                }
                else if(symbol->type.base==Sfloat){
                    char buf1[8],buf2[8];
                    char *addr=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    char *rst=getrst(file,curtac->rst,cfgid,buf2);
                    fprintf(file, "\tflw %s, 0(%s)\n",rst,addr);
                    storerst(file,curtac->rst,cfgid,rst);
                }
            }
            else if(curtac->rst.optype==OPreg && curtac->rst.regtype==regint){
                char buf1[8],buf2[8];
                char *addr=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *rst=getrst(file,curtac->rst,cfgid,buf2);
                fprintf(file,"\tlw %s, 0(%s)\n",rst,addr);
                storerst(file,curtac->rst,cfgid,rst);
            }
            else if(curtac->rst.optype==OPreg && curtac->rst.regtype==regfloat){
                char buf1[8],buf2[8];
                char *addr=getop(file,curtac->opd1,cfgid,"t6",buf1);
                char *rst=getrst(file,curtac->rst,cfgid,buf2);
                fprintf(file,"\tflw %s, 0(%s)\n",rst,addr);
                storerst(file,curtac->rst,cfgid,rst);
            }
            break;
        }

        case IRstore:{
            bool iffloat=((curtac->rst.optype==OPreg && curtac->rst.regtype==regfloat) || curtac->rst.optype==OPconstfloat)?true:false;
            bool ifadsfloat=((curtac->opd1.optype==OPreg && curtac->opd1.adstype==adsfloat) || (curtac->opd1.optype==OPvar && symbolset.sets[curtac->opd1.data.symbolads].type.base==Sfloat));
            if(curtac->opd2.optype==OPnull){
                char buf1[8],buf2[8];
                char *addr=getop(file,curtac->opd1,cfgid,"t6",buf1);
                if(!iffloat && !ifadsfloat){
                    char *val=getop(file,curtac->rst,cfgid,"t5",buf2);
                    fprintf(file, "\tsw %s, 0(%s)\n",val,addr);
                }
                else if(ifadsfloat && iffloat){
                    char *val=getfop(file,curtac->rst,cfgid,"ft11","t5",buf2);
                    fprintf(file,"\tfsw %s, 0(%s)\n",val,addr);
                }
                else if(ifadsfloat){//存一个整数进去
                    char *val=getop(file,curtac->rst,cfgid,"t5",buf2);
                    fprintf(file,"\tfcvt.s.w ft11, %s\n",val);
                    fprintf(file,"\tfsw ft11, 0(%s)\n",addr);
                }
                else if(iffloat){//截断
                    char *val=getfop(file,curtac->rst,cfgid,"ft11","t5",buf2);
                    fprintf(file,"\tfcvt.w.s t5, %s, rtz\n",val);
                    fprintf(file,"\tsw t5, 0(%s)\n",addr);
                }
            }
            else if(curtac->opd2.optype==OPconstint){
                int offset=curtac->opd2.data.constint;
                char buf1[8],buf3[8];
                char *addr=getop(file,curtac->opd1,cfgid,"t6",buf1);
                if(!iffloat){
                    char *val=getop(file,curtac->rst,cfgid,"t5",buf3);
                    if(offset>=-2048 && offset<2048){
                        if(!ifadsfloat)fprintf(file,"\tsw %s, %d(%s)\n",val,offset,addr);
                        else{
                            fprintf(file,"\tfcvt.s.w ft11, %s\n",val);
                            fprintf(file,"\tfsw ft11, %d(%s)\n",offset,addr);
                        }
                    }
                    else{
                        fprintf(file,"\tli t4, %d\n",offset);
                        fprintf(file,"\tadd t4, %s, t4\n",addr);
                        if(!ifadsfloat){
                            fprintf(file,"\tsw %s, 0(t4)\n",val);
                        }
                        else{
                            fprintf(file,"\tfcvt.s.w ft11, %s\n",val);
                            fprintf(file,"\tfsw ft11, 0(t4)\n");
                        }
                    }
                }
                else{
                    char *val=getfop(file,curtac->rst,cfgid,"ft11","t5",buf3);
                    if(offset>=-2048 && offset<2048){
                        if(ifadsfloat)fprintf(file,"\tfsw %s, %d(%s)\n",val,offset,addr);
                        else{
                            fprintf(file,"\tfcvt.w.s t5, %s, rtz\n",val);
                            fprintf(file,"\tsw t5, %d(%s)\n",offset,addr);
                        }
                    }
                    else{
                        fprintf(file,"\tli t5, %d\n",offset);
                        fprintf(file,"\tadd t4, %s, t5\n",addr);
                        if(ifadsfloat)fprintf(file,"\tfsw %s, 0(t4)\n",val);
                        else{
                            fprintf(file,"\tfcvt.w.s t5, %s, rtz\n",val);
                            fprintf(file,"\tsw t5, 0(t4)\n");
                        }
                    }
                }
            }
            break;
        }
        
        case IRads:{
            char buf1[8],buf2[8],buf3[8];
            char *base=getop(file,curtac->opd1,cfgid,"t6",buf1);
            char *rst=getrst(file,curtac->rst,cfgid,buf3);
            if(curtac->opd2.optype==OPconstint){
                if(curtac->opd2.data.constint>=-2048 && curtac->opd2.data.constint<2048){
                    fprintf(file,"\taddi %s, %s, %d\n",rst,base,curtac->opd2.data.constint);
                }
                else{
                    char *index=getop(file,curtac->opd2, cfgid,"t5",buf2);
                    fprintf(file,"\tadd %s, %s, %s\n",rst,base,index);
                }
            }
            else{
                char *index=getop(file,curtac->opd2, cfgid,"t5",buf2);
                fprintf(file,"\tadd %s, %s, %s\n",rst,base,index);
            }
            storerst(file,curtac->rst,cfgid,rst);
            break;
        }
        
        case IRreturn:{
            bool iffloat=(roughbb.funcsymbolset[cfgid]->type.base==Sfloat);
            if(curtac->opd1.optype==OPconstint){
                if(!iffloat){
                    if(curtac->opd1.data.constint>=-2048 && curtac->opd1.data.constint<2048){
                        fprintf(file,"\tli a0, %d\n",curtac->opd1.data.constint);
                    }
                    else{
                        char buf1[8];
                        char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                        fprintf(file,"\tmv a0, %s\n",opd1);
                    }
                }
                else{
                    char buf[8];
                    char *liop=getfop(file,curtac->opd1,cfgid,"ft11","t6",buf);
                    fprintf(file,"\tfmv.s fa0, %s\n",liop);
                }
            }
            else if(curtac->opd1.optype==OPconstfloat){
                if(iffloat){
                    __uint32_t tempopd;
                    memcpy(&tempopd,&curtac->opd1.data.constfloat,sizeof(tempopd));
                    fprintf(file,"\tli t6, %u\n",tempopd);
                    fprintf(file,"\tfmv.w.x fa0, t6\n");
                }
                else{
                    char buf[8];
                    char *floatop=getfop(file,curtac->opd1,cfgid,"ft11","t5",buf);
                    fprintf(file,"\tfcvt.w.s t6, %s\n",floatop);
                    fprintf(file,"\tmv a0, t6\n");
                }
            }
            else if(curtac->opd1.optype==OPreg && curtac->opd1.regtype==regint){
                if(!iffloat){
                    char buf1[8];
                    char *opd1=getop(file,curtac->opd1,cfgid,"t6",buf1);
                    fprintf(file,"\tmv a0, %s\n",opd1);
                }
                else{
                    char buf[8];
                    char *opd1=getfop(file,curtac->opd1,cfgid,"ft11","t6",buf);
                    fprintf(file,"\tfmv.s fa0, %s\n",opd1);
                }
            }
            else if(curtac->opd1.optype!=OPnull){
                if(iffloat){
                    char buf1[8];
                    char *opd1=getfop(file,curtac->opd1,cfgid,"ft11","t6",buf1);
                    fprintf(file,"\tfmv.s fa0, %s\n",opd1);
                }
                else{
                    char buf1[8];
                    char *opd1=getfop(file,curtac->opd1,cfgid,"ft11","t6",buf1);
                    fprintf(file,"\tfcvt.w.s t6, %s, rtz\n",opd1);
                    fprintf(file,"\tmv a0, t6\n");
                }
            }
            fprintf(file,"\tj %s.Lepilogue%d\n",roughbb.funcsymbolset[cfgid]->symname,cfgid);
            break;
        }

        case IRmemset:{
            char buf1[8],buf2[8];
            char *addr=getop(file,curtac->opd1,cfgid,"t6",buf1);
            char *size=getop(file,curtac->opd2,cfgid,"t5",buf2);
            fprintf(file,"\tmv a0, %s\n",addr);
            fprintf(file,"\tli a1, 0\n");
            fprintf(file,"\tmv a2, %s\n",size);
            fprintf(file,"\tcall memset\n");
            break;
        }

        default:break;
    }
}

void ASM(FILE *file){
    // FILE *tmp=tmpfile();
    // FILE *real_out=file; 
    // if(op_flag){
    //     if(!tmp){perror("tmpfile");exit(1);}
    //     file=tmp;          
    // }
    ifuse_arg=(bool*)calloc(tacset.codenum,sizeof(bool));
    flabelidx=label.labelidx;

    bool ifrodata=false;
    bool ifdata=false;
    bool ifbss=false;
    for(int i=0;i<symbolset.symbolsize;i++){
        if(!symbolset.ifused[i])continue;
        Symbol *symbol=&(symbolset.sets[i]);
        if(symbol->type.ifvar && symbol->infor.var.ifglobal && symbol->type.ifconst && symbol->type.ndim)ifrodata=true;
        if(symbol->type.ifvar && symbol->infor.var.ifglobal && !symbol->type.ifconst && symbol->infor.var.inited)ifdata=true;
        if(symbol->type.ifvar && symbol->infor.var.ifglobal && !symbol->type.ifconst && !symbol->infor.var.inited)ifbss=true;
    }

    fprintf(file,".attribute arch, \"rv64i2p1_m2p0_a2p1_f2p2_d2p2_c2p0_zicsr2p0_zifencei2p0\"\n");
    fprintf(file,".text\n");

    if(ifrodata){
        fprintf(file,".section .rodata\n");
        for(int i=0;i<symbolset.symbolsize;i++){
            if(!symbolset.ifused[i])continue;
            Symbol *symbol=&(symbolset.sets[i]);
            if((symbol->type.ifvar && symbol->infor.var.ifglobal && symbol->type.ifconst && symbol->type.ndim)){
                fprintf(file,".globl %s\n",symbol->symname);
                fprintf(file,".type %s, @object\n",symbol->symname);
                fprintf(file,".align 2\n");
                fprintf(file,"%s:\n",symbol->symname);
                int size=1;
                if(symbol->type.base==Sint){
                    for(int j=0;j<symbol->type.ndim;j++)size*=symbol->type.dim[j];
                    if(symbol->infor.var.intarray){
                        fprintf(file,".size %s, %d\n",symbol->symname,size*4);
                        for(int k=0;k<size;k++)fprintf(file,".word %d\n",symbol->infor.var.intarray[k]);
                    }
                    else{
                        fprintf(file," .size %s, %d\n",symbol->symname,size*4);
                    }
                }
                else if(symbol->type.base==Sfloat){
                    for(int j=0;j<symbol->type.ndim;j++)size*=symbol->type.dim[j];
                    if(symbol->infor.var.floatarray)for(int k=0;k<size;k++)fprintf(file,".float %f\n",symbol->infor.var.floatarray[k]);
                    else{
                        fprintf(file,".size %s, %d\n",symbol->symname,size*4);
                    }
                }
            }
        }
    }

    if(ifdata){
        fprintf(file,".section .data\n");
        for(int i=0;i<symbolset.symbolsize;i++){
            if(!symbolset.ifused[i])continue;
            Symbol *symbol=&(symbolset.sets[i]);
            if((symbol->type.ifvar && symbol->infor.var.ifglobal && !symbol->type.ifconst && symbol->infor.var.inited)){
                fprintf(file,".globl %s\n",symbol->symname);
                fprintf(file,".type %s, @object\n",symbol->symname);
                fprintf(file,".align 2\n");
                fprintf(file,"%s:\n",symbol->symname);
                int size=1;
                if(symbol->type.ndim){
                    if(symbol->type.base==Sint){
                        for(int j=0;j<symbol->type.ndim;j++)size*=symbol->type.dim[j];
                        if(symbol->infor.var.intarray){
                            fprintf(file,".size %s, %d\n",symbol->symname,size*4);
                            bool ifzero=false;
                            for(int k=0;k<size;k++)if(symbol->infor.var.intarray[k])ifzero=true;
                            if(ifzero)for(int k=0;k<size;k++)fprintf(file,".word %d\n",symbol->infor.var.intarray[k]);
                            else fprintf(file,".zero %d\n",size*4);
                        }
                        else{
                            fprintf(file,".size %s, %d\n",symbol->symname,size*4);
                        }
                    }
                    else if(symbol->type.base==Sfloat){
                        for(int j=0;j<symbol->type.ndim;j++)size*=symbol->type.dim[j];
                        if(symbol->infor.var.floatarray){
                            bool ifzero=false;
                            for(int k=0;k<size;k++)if(symbol->infor.var.floatarray[k])ifzero=true;
                            if(ifzero)for(int k=0;k<size;k++)fprintf(file,".float %f\n",symbol->infor.var.floatarray[k]);
                            else fprintf(file,".zero %d\n",size*4);
                        }
                        else{
                            fprintf(file,".size %s, %d\n",symbol->symname,size*4);
                        }
                    }
                }
                else{
                    if(symbol->type.base==Sint)fprintf(file,".word %d\n",symbol->infor.var.constint);
                    else if(symbol->type.base==Sfloat)fprintf(file,".float %f\n",symbol->infor.var.constfloat);
                }
            }
        }
    }

    if(ifbss){
        fprintf(file,".section .bss\n");
        for(int i=0;i<symbolset.symbolsize;i++){
            if(!symbolset.ifused[i])continue;
            Symbol *symbol=&(symbolset.sets[i]);
            if((symbol->type.ifvar && symbol->infor.var.ifglobal && !symbol->type.ifconst && !symbol->infor.var.inited)){
                fprintf(file,".globl %s\n",symbol->symname);
                fprintf(file,".type %s, @object\n",symbol->symname);
                fprintf(file,".align 2\n");
                fprintf(file,"%s:\n",symbol->symname);
                int size=1;
                if(symbol->type.ndim){
                    for(int j=0;j<symbol->type.ndim;j++)size*=symbol->type.dim[j];
                    fprintf(file,".size %s, %d\n",symbol->symname,size*4);
                    fprintf(file,".zero %d\n",size*4);
                }
                else{
                    fprintf(file,".size %s, 4\n",symbol->symname);
                    fprintf(file,".zero 4\n");
                }
            }
        }
    }

    fprintf(file,".text\n");
    for(int i=0;i<roughbb.funcnum;i++){
        fprintf(file,".globl %s\n",roughbb.funcsymbolset[i]->symname);
        fprintf(file,".type %s, @function\n",roughbb.funcsymbolset[i]->symname);
        fprintf(file,"%s:\n",roughbb.funcsymbolset[i]->symname);
        if(all_prologue[i]->frame_size){
            if(-all_prologue[i]->frame_size<-2048){
                char buf[8];
                IRoperand temp;
                temp.optype=OPconstint;
                temp.data.constint=-all_prologue[i]->frame_size;
                char *index=getop(file,temp,i,"t6",buf);
                fprintf(file,"\tadd sp, sp, %s\n",index);//用add指令下沉
            }
            else fprintf(file,"\taddi sp, sp, -%d\n",all_prologue[i]->frame_size);
        }

        if(all_prologue[i]->fp_offset>=2048){
            char buf[8];
            IRoperand temp;
            temp.optype=OPconstint;
            temp.data.constint=all_prologue[i]->fp_offset;
            char *index=getop(file,temp,i,"t6",buf);
            fprintf(file,"\tadd t6, sp, %s\n",index);
            fprintf(file,"\tsd s0, 0(t6)\n");
        }
        else{
            fprintf(file,"\tsd s0, %d(sp)\n",all_prologue[i]->fp_offset);
        }

        fprintf(file,"\taddi s0, sp, 0\n");
        if(all_prologue[i]->ifra){
            if(all_prologue[i]->ra_offset>=2048){
                char buf[8];
                IRoperand temp;
                temp.optype=OPconstint;
                temp.data.constint=all_prologue[i]->ra_offset;
                char *index=getop(file,temp,i,"t6",buf);
                fprintf(file,"\tadd t6, sp, %s\n",index);
                fprintf(file,"\tsd ra, 0(t6)\n");
            }
            else{
                fprintf(file,"\tsd ra, %d(sp)\n",all_prologue[i]->ra_offset);
            }
        }
        for(int j=0;j<12;j++){
            if(all_prologue[i]->s_save_offset[j]!=-1){
                if(all_prologue[i]->s_save_offset[j]>=2048){
                    char buf[8];
                    IRoperand temp;
                    temp.optype=OPconstint;
                    temp.data.constint=all_prologue[i]->s_save_offset[j];
                    char *index=getop(file,temp,i,"t6",buf);
                    fprintf(file,"\tadd t6, sp, %s\n",index);
                    fprintf(file,"\tsd s%d, 0(t6)\n",j);
                }
                else{
                    fprintf(file,"\tsd s%d, %d(sp)\n",j,all_prologue[i]->s_save_offset[j]);
                }
            }
        }
        for(int j=0;j<12;j++){
            if(all_prologue[i]->fs_save_offset[j]!=-1){
                if(all_prologue[i]->fs_save_offset[j]>=2048){
                    char buf[8];
                    IRoperand temp;
                    temp.optype=OPconstint;
                    temp.data.constint=all_prologue[i]->fs_save_offset[j];
                    char *index=getop(file,temp,i,"t6",buf);
                    fprintf(file,"\tadd t6, sp, %s\n",index);
                    fprintf(file,"\tfsd fs%d, 0(t6)\n",j);
                }
                else{
                    fprintf(file,"\tfsd fs%d, %d(sp)\n",j,all_prologue[i]->fs_save_offset[j]);
                }
            }
        }
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        for(int j=0;j<cfg->blocknum;j++){
            Bblock *curblock=&(cfg->bblock[j]);
            fprintf(file,"%s.L%d:\n",roughbb.funcsymbolset[i]->symname,curblock->blocklabel);
            for(int k=curblock->startcode;k<=curblock->endcode;k++){
                Tac *curtac=&(tacset.taccode[k]);
                emit_asm(file,curblock,curtac,i,k,j);
            }
        }

        fprintf(file,"%s.Lepilogue%d:\n",roughbb.funcsymbolset[i]->symname,i);
        for(int j=0;j<12;j++){
            if(all_prologue[i]->fs_save_offset[j]!=-1){
                if(all_prologue[i]->fs_save_offset[j]>=2048){
                    char buf[8];
                    IRoperand temp;
                    temp.optype=OPconstint;
                    temp.data.constint=all_prologue[i]->fs_save_offset[j];
                    char *index=getop(file,temp,i,"t6",buf);
                    fprintf(file,"\tadd t6, sp, %s\n",index);
                    fprintf(file,"\tfld fs%d, 0(t6)\n",j);
                }
                else{
                    fprintf(file,"\tfld fs%d, %d(sp)\n",j,all_prologue[i]->fs_save_offset[j]);
                }
            }
        }
        for(int j=0;j<12;j++){
            if(all_prologue[i]->s_save_offset[j]!=-1){
                if(all_prologue[i]->s_save_offset[j]>=2048){
                    char buf[8];
                    IRoperand temp;
                    temp.optype=OPconstint;
                    temp.data.constint=all_prologue[i]->s_save_offset[j];
                    char *index=getop(file,temp,i,"t6",buf);
                    fprintf(file,"\tadd t6, sp, %s\n",index);
                    fprintf(file,"\tld s%d, 0(t6)\n",j);
                }
                else{
                    fprintf(file,"\tld s%d, %d(sp)\n",j,all_prologue[i]->s_save_offset[j]);
                }
            }
        }

        if(all_prologue[i]->fp_offset>=2048){
            char buf[8];
            IRoperand temp;
            temp.optype=OPconstint;
            temp.data.constint=all_prologue[i]->fp_offset;
            char *index=getop(file,temp,i,"t6",buf);
            fprintf(file,"\tadd t6, sp, %s\n",index);
            fprintf(file,"\tld s0, 0(t6)\n");
        }
        else fprintf(file,"\tld s0, %d(sp)\n",all_prologue[i]->fp_offset);

        if(all_prologue[i]->ifra){
            if(all_prologue[i]->ra_offset>=2048){
                char buf[8];
                IRoperand temp;
                temp.optype=OPconstint;
                temp.data.constint=all_prologue[i]->ra_offset;
                char *index=getop(file,temp,i,"t6",buf);
                fprintf(file,"\tadd t6, sp, %s\n",index);
                fprintf(file,"\tld ra, 0(t6)\n");
            }
            else{
                fprintf(file,"\tld ra, %d(sp)\n",all_prologue[i]->ra_offset);
            }
        }
        if(all_prologue[i]->frame_size){
            if(all_prologue[i]->frame_size>=2048){
                char buf[8];
                IRoperand temp;
                temp.optype=OPconstint;
                temp.data.constint=all_prologue[i]->frame_size;
                char *index=getop(file,temp,i,"t6",buf);
                fprintf(file,"\tadd sp, sp, %s\n",index);
            }
            else{
                fprintf(file,"\taddi sp, sp, %d\n",all_prologue[i]->frame_size);
            }
        }
        fprintf(file,"\tret\n");
        fprintf(file,".size %s, .-%s\n",roughbb.funcsymbolset[i]->symname,roughbb.funcsymbolset[i]->symname);
    }

    free(ifuse_arg);
    // if(op_flag){
    //     rewind(tmp);
    //     peephole_optimize_fp(tmp,real_out);
    //     fclose(tmp);
    // }
}
