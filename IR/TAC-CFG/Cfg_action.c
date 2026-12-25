#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Symbolset symbolset;
extern Label label;

bool isnotsys(char *temp){
    if(!strcmp(temp,"getint") || !strcmp(temp,"getch") || !strcmp(temp,"getfloat") ||
    !strcmp(temp,"getarray") || !strcmp(temp,"getfarray") || !strcmp(temp,"putint") ||
    !strcmp(temp,"putch") || !strcmp(temp,"putfloat") || !strcmp(temp,"putarray") ||
    !strcmp(temp,"putfarray") || !strcmp(temp,"putf") || !strcmp(temp,"starttime") ||
    !strcmp(temp,"stoptime"))return false;
    else return true;
}

void Initbb(){
    roughbb.volume=20;
    roughbb.funcnum=0;
    roughbb.funcsymbolset=(Symbol**)malloc(sizeof(Symbol*)*roughbb.volume);
    roughbb.bbend=(int*)malloc(sizeof(int)*roughbb.volume);
}

void largerbb(){
    roughbb.volume*=2;
    roughbb.funcsymbolset=realloc(roughbb.funcsymbolset,sizeof(Symbol*)*roughbb.volume);
    roughbb.bbend=realloc(roughbb.bbend,sizeof(int)*roughbb.volume);
}

int cmp_inc(const void *a,const void *b){
    const Symbol *symbola=*(const Symbol**)a;
    const Symbol *symbolb=*(const Symbol**)b;
    return symbola->infor.func.funclabel-symbolb->infor.func.funclabel;
}

void Generate_roughbb(){
    for(int i=0;i<symbolset.symbolsize;i++){
        if(!symbolset.ifused[i])continue;
        if(symbolset.sets[i].type.ifvar==false && isnotsys(symbolset.sets[i].symname)){
            // printf("%s  %d\n",symbolset.sets[i].symname,symbolset.sets[i].infor.func.funclabel);
            if(roughbb.funcnum>=roughbb.volume)largerbb();
            roughbb.funcsymbolset[roughbb.funcnum++]=&(symbolset.sets[i]);//添加阶段，bbend在sort阶段
        }
    }
    // printf("functions: %d\n",roughbb.funcnum);
    qsort(roughbb.funcsymbolset,roughbb.funcnum,sizeof(Symbol*),cmp_inc);
    for(int i=0;i<roughbb.funcnum-1;i++){
        roughbb.bbend[i]=label.labelset[roughbb.funcsymbolset[i+1]->infor.func.funclabel]-1;
    }
    roughbb.bbend[roughbb.funcnum-1]=tacset.codenum-1;
}

void addedge(CFG *cfg,int frontblock,int backblock){
    cfg->bblock[frontblock].backnum++;
    cfg->bblock[backblock].frontnum++;

    cfg->bblock[frontblock].back=realloc(cfg->bblock[frontblock].back,sizeof(int)*(cfg->bblock[frontblock].backnum));
    cfg->bblock[frontblock].back[cfg->bblock[frontblock].backnum-1]=backblock;

    cfg->bblock[backblock].front=realloc(cfg->bblock[backblock].front,sizeof(int)*(cfg->bblock[backblock].frontnum));
    cfg->bblock[backblock].front[cfg->bblock[backblock].frontnum-1]=frontblock;
}

void Generate_funcbb(int funcindex){
    int startcode=label.labelset[roughbb.funcsymbolset[funcindex]->infor.func.funclabel];
    int endcode=roughbb.bbend[funcindex];
    // printf("start:%d    end:%d\n",startcode,endcode);
    int blocknums=0;
    int *temparray=NULL;
    CFG *cfg=(CFG*)malloc(sizeof(CFG));
    cfg->bblock=NULL;
    cfg->labelid=(int*)calloc(label.labelidx,sizeof(int));
    // printf("label:%d\n",label.labelidx);
    cfg->funclabel=roughbb.funcsymbolset[funcindex]->infor.func.funclabel;
    for(int i=startcode;i<=endcode;i++){
        if(tacset.taccode[i].irop==IRlabel){
            blocknums++;
            temparray=realloc(temparray,sizeof(int)*blocknums);
            temparray[blocknums-1]=i;//初步记录开始标签，少一个循环,记录每个block的开始代码行
            // printf(" %d   %d   %d\n",i,tacset.taccode[i].opd1.data.labelads,blocknums);
            cfg->labelid[tacset.taccode[i].opd1.data.labelads]=blocknums-1;//牺牲空间换快速查找吧
        }
    }
    cfg->blocknum=blocknums;
    cfg->bblock=(Bblock*)malloc(sizeof(Bblock)*(cfg->blocknum));
    for(int i=0;i<blocknums;i++){
        cfg->bblock[i].startcode=temparray[i];
        cfg->bblock[i].frontnum=0;
        cfg->bblock[i].backnum=0;
        cfg->bblock[i].blocklabel=tacset.taccode[cfg->bblock[i].startcode].opd1.data.labelads;
        cfg->bblock[i].back=NULL;
        cfg->bblock[i].front=NULL;
        cfg->bblock[i].phiset.phicode=NULL;
        cfg->bblock[i].phiset.phinum=0;
        if(i==blocknums-1){
            cfg->bblock[i].endcode=endcode;
        }
        else{
            cfg->bblock[i].endcode=temparray[i+1]-1;
        }
    }
    free(temparray);
    for(int i=0;i<cfg->blocknum;i++){
        Tac *temp=&(tacset.taccode[cfg->bblock[i].endcode]);
        // printf("endcode: %d\n",cfg->bblock[i].endcode);
        if(temp->irop==IRbr){
            int blockopd1=cfg->labelid[temp->opd1.data.labelads];
            int blockopd2=cfg->labelid[temp->opd2.data.labelads];
            addedge(cfg,i,blockopd1);
            addedge(cfg,i,blockopd2);
        }
        else if(temp->irop==IRgoto){
            int blockopd=cfg->labelid[temp->opd1.data.labelads];
            addedge(cfg,i,blockopd);
        }
        else if(temp->irop==IRreturn);//规定return是无后继的
        else{
            if(i+1<cfg->blocknum)addedge(cfg,i,i+1);//顺序进入
        }
    }
    CFG *oldcfg=roughbb.funcsymbolset[funcindex]->infor.func.funcfg?roughbb.funcsymbolset[funcindex]->infor.func.funcfg:NULL;
    roughbb.funcsymbolset[funcindex]->infor.func.funcfg=cfg;
    if(oldcfg){
        for(int i=0;i<oldcfg->blocknum;i++){
            free(oldcfg->bblock[i].front);
            free(oldcfg->bblock[i].back);
        }
        free(oldcfg->bblock);
        free(oldcfg->labelid);
        free(oldcfg);
    }
}



