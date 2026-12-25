#include "Basic_datastructure.h"

extern Roughbb roughbb;
extern Tacset tacset;
extern Label label;
void replace_load(int begin,int end,IRoperand rst,IRoperand opd1);
void replacing_wholetac(int begin,int end,IRoperand rst,IRoperand re_rst);
void folding_wholecfg(CFG *cfg,int begin,int end);

void replace_load(int begin,int end,IRoperand rst,IRoperand opd1){  //实际上，这是危险的，比如他可能会直接破坏循环判断，所以不要涉及数组
    for(int i=begin;i<=end;i++){
        Tac *temp=&(tacset.taccode[i]);
        if(temp->irop==IRlabel)return;//保守操作，仅在block内操作
        else if(temp->irop==IRcall)return;
        else if(temp->irop==IRstore)return;//遇到下一个store就停止，因为赋新值了
        else if(temp->irop==IRload){
            if(temp->opd1.optype==OPvar && temp->opd1.data.symbolads==opd1.data.symbolads){
                replacing_wholetac(i+1,end,rst,temp->rst);
                break;
            }
        }
        else continue;
    }
}

void replacing_wholetac(int begin,int end,IRoperand rst,IRoperand re_rst){//rst是替换，re_rst是被替换
    for(int i=begin;i<=end;i++){
        Tac *temp=&(tacset.taccode[i]);
        if(temp->irop==IRcall)return;//禁用函数调用，隐式的block交叉
        if(temp->irop==IRlabel || temp->irop==IRgoto || temp->irop==IRparam)continue;
        if(temp->irop==IRadd || temp->irop==IRsub || temp->irop==IRdiv || temp->irop==IRmod || temp->irop==IRmul ||
        temp->irop==IRequal || temp->irop==IRmequal || temp->irop==IRlequal || temp->irop==IRnequal || temp->irop==IRless ||
        temp->irop==IRmore){
            if(temp->opd1.optype==OPreg && temp->opd1.regid==re_rst.regid){
                temp->opd1=rst;
            //     printf("take%d\n",i);
            // printf("reg:%d\n",re_rst.regid);
            }
            if(temp->opd2.optype==OPreg && temp->opd2.regid==re_rst.regid){
                temp->opd2=rst;
            //     printf("take%d\n",i);
            // printf("reg:%d\n",re_rst.regid);
            }
        }
        else if(temp->irop==IRreturn){
            if(temp->opd1.optype==OPreg && temp->opd1.regid==re_rst.regid)temp->opd1=rst;
        }
        else if(temp->irop==IRstore){
            if(temp->opd2.optype==OPreg && temp->opd2.regid==re_rst.regid)temp->opd2=rst;
            if(temp->rst.optype==OPreg && temp->rst.regid==re_rst.regid){
                temp->rst=rst;
                if(temp->opd1.optype==OPvar && temp->opd2.optype==OPnull)
                replace_load(i+1,end,rst,temp->opd1);//保守做法，不涉及数组的操作
            }
        }
        else if(temp->irop==IRbr){
            if(temp->rst.optype==OPreg && temp->rst.regid==re_rst.regid)temp->rst=rst;
            // else if(temp->rst.optype==OPconstint && temp->rst.data.constint==re_rst.data.constint)temp->rst=rst;
        }
        else if(temp->irop==IRmov){
            if(temp->opd1.optype==OPreg && temp->opd1.regid==re_rst.regid)temp->opd1=rst;
            replacing_wholetac(i+1,end,rst,temp->rst);
        }
        else if(temp->irop==IRads){
            if(temp->opd2.optype==OPreg && temp->opd2.regid==re_rst.regid)temp->opd2=rst;
        }
        else if(temp->irop==IRarg){
            if(temp->opd1.optype==OPreg && temp->opd1.regid==re_rst.regid)temp->opd1=rst;
        }
    }
}

void folding_wholecfg(CFG *cfg,int begin,int end){
    for(int i=begin;i<=end;i++){
        Tac curcode=tacset.taccode[i];
        if(curcode.irop==IRadd){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=curcode.opd1.data.constint+curcode.opd2.data.constint;
            }
            else if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constint+curcode.opd2.data.constfloat;
            }
            else if(curcode.opd2.optype==OPconstint && curcode.opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constfloat+curcode.opd2.data.constint;
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constfloat+curcode.opd2.data.constfloat;
            }
            else if(curcode.opd1.optype==OPconstfloat && !curcode.opd1.data.constfloat){
                replacing_wholetac(i+1,end,curcode.opd2,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstint && !curcode.opd1.data.constint){
                replacing_wholetac(i+1,end,curcode.opd2,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && !curcode.opd2.data.constfloat){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstint && !curcode.opd2.data.constint){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            if(re.optype!=OPnull){
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRsub){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=curcode.opd1.data.constint-curcode.opd2.data.constint;
            }
            else if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constint-curcode.opd2.data.constfloat;
            }
            else if(curcode.opd2.optype==OPconstint && curcode.opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constfloat-curcode.opd2.data.constint;
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constfloat-curcode.opd2.data.constfloat;
            }
            else if(curcode.opd2.optype==OPconstfloat && !curcode.opd2.data.constfloat){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstint && !curcode.opd2.data.constint){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            if(re.optype!=OPnull){
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRmul){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=curcode.opd1.data.constint*curcode.opd2.data.constint;
            }
            else if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constint*curcode.opd2.data.constfloat;
            }
            else if(curcode.opd2.optype==OPconstint && curcode.opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constfloat*curcode.opd2.data.constint;
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constfloat*curcode.opd2.data.constfloat;
            }
            else if(curcode.opd1.optype==OPconstfloat && !curcode.opd1.data.constfloat){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstint && !curcode.opd1.data.constint){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && !curcode.opd2.data.constfloat){
                replacing_wholetac(i+1,end,curcode.opd2,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstint && !curcode.opd2.data.constint){
                replacing_wholetac(i+1,end,curcode.opd2,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd1.data.constfloat==1.0){
                replacing_wholetac(i+1,end,curcode.opd2,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstint && curcode.opd1.data.constint==1){
                replacing_wholetac(i+1,end,curcode.opd2,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd2.data.constfloat==1.0){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstint && curcode.opd2.data.constint==1){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            if(re.optype!=OPnull){
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRdiv){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=curcode.opd1.data.constint/curcode.opd2.data.constint;
            }
            else if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constint/curcode.opd2.data.constfloat;
            }
            else if(curcode.opd2.optype==OPconstint && curcode.opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constfloat/curcode.opd2.data.constint;
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstfloat){
                re.optype=OPconstfloat;
                re.data.constfloat=curcode.opd1.data.constfloat/curcode.opd2.data.constfloat;
            }
            else if(curcode.opd1.optype==OPconstfloat && !curcode.opd1.data.constfloat){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstint && !curcode.opd1.data.constint){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd2.data.constfloat==1.0){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstint && curcode.opd2.data.constint==1){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            if(re.optype!=OPnull){
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRmod){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                re.data.constint=curcode.opd1.data.constint%curcode.opd2.data.constint;
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd1.data.constfloat==0.0){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstint && curcode.opd1.data.constint==0){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd2.data.constfloat==1.0){
                re.optype=OPconstint;
                re.data.constint=0;
            }
            else if(curcode.opd2.optype==OPconstint && curcode.opd2.data.constint==1){
                re.optype=OPconstint;
                re.data.constint=0;
            }
            if(re.optype!=OPnull){
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRequal){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                if(curcode.opd1.data.constint==curcode.opd2.data.constint)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                if(curcode.opd1.data.constfloat==curcode.opd2.data.constfloat)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=curcode.opd1.data.constfloat;
                opdconst2=(float)(curcode.opd2.data.constint);
                re.optype=OPconstint;
                if(opdconst1==opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=(float)(curcode.opd1.data.constint);
                opdconst2=curcode.opd2.data.constfloat;
                re.optype=OPconstint;
                if(opdconst1==opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRnequal){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                if(curcode.opd1.data.constint==curcode.opd2.data.constint)re.data.constint=0;
                else re.data.constint=1;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                if(curcode.opd1.data.constfloat==curcode.opd2.data.constfloat)re.data.constint=2;
                else re.data.constint=1;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=curcode.opd1.data.constfloat;
                opdconst2=(float)(curcode.opd2.data.constint);
                re.optype=OPconstint;
                if(opdconst1==opdconst2)re.data.constint=0;
                else re.data.constint=1;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=(float)(curcode.opd1.data.constint);
                opdconst2=curcode.opd2.data.constfloat;
                re.optype=OPconstint;
                if(opdconst1==opdconst2)re.data.constint=0;
                else re.data.constint=1;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRlequal){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                if(curcode.opd1.data.constint<=curcode.opd2.data.constint)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                if(curcode.opd1.data.constfloat<=curcode.opd2.data.constfloat)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=curcode.opd1.data.constfloat;
                opdconst2=(float)(curcode.opd2.data.constint);
                re.optype=OPconstint;
                if(opdconst1<=opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=(float)(curcode.opd1.data.constint);
                opdconst2=curcode.opd2.data.constfloat;
                re.optype=OPconstint;
                if(opdconst1<=opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRmequal){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                if(curcode.opd1.data.constint>=curcode.opd2.data.constint)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                if(curcode.opd1.data.constfloat>=curcode.opd2.data.constfloat)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=curcode.opd1.data.constfloat;
                opdconst2=(float)(curcode.opd2.data.constint);
                re.optype=OPconstint;
                if(opdconst1>=opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=(float)(curcode.opd1.data.constint);
                opdconst2=curcode.opd2.data.constfloat;
                re.optype=OPconstint;
                if(opdconst1>=opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRmore){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                if(curcode.opd1.data.constint>curcode.opd2.data.constint)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                if(curcode.opd1.data.constfloat>curcode.opd2.data.constfloat)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=curcode.opd1.data.constfloat;
                opdconst2=(float)(curcode.opd2.data.constint);
                re.optype=OPconstint;
                if(opdconst1>opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=(float)(curcode.opd1.data.constint);
                opdconst2=curcode.opd2.data.constfloat;
                re.optype=OPconstint;
                if(opdconst1>opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRless){
            IRoperand re;
            re.optype=OPnull;
            if(curcode.opd1.optype==OPconstint && curcode.opd2.optype==OPconstint){
                re.optype=OPconstint;
                if(curcode.opd1.data.constint<curcode.opd2.data.constint)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstfloat){
                re.optype=OPconstint;
                if(curcode.opd1.data.constfloat<curcode.opd2.data.constfloat)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd1.optype==OPconstfloat && curcode.opd2.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=curcode.opd1.data.constfloat;
                opdconst2=(float)(curcode.opd2.data.constint);
                re.optype=OPconstint;
                if(opdconst1<opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
            else if(curcode.opd2.optype==OPconstfloat && curcode.opd1.optype==OPconstint){
                float opdconst1,opdconst2;
                opdconst1=(float)(curcode.opd1.data.constint);
                opdconst2=curcode.opd2.data.constfloat;
                re.optype=OPconstint;
                if(opdconst1<opdconst2)re.data.constint=1;
                else re.data.constint=0;
                replacing_wholetac(i+1,end,re,curcode.rst);
            }
        }
        else if(curcode.irop==IRbr){
            if(curcode.rst.optype==OPconstfloat){
                if(curcode.rst.data.constfloat){
                    tacset.taccode[i].irop=IRgoto;
                    tacset.taccode[i].opd2.optype=OPnull;
                    tacset.taccode[i].rst.optype=OPnull;
                }
                else{
                    tacset.taccode[i].irop=IRgoto;
                    tacset.taccode[i].opd1.data.labelads=tacset.taccode[i].opd2.data.labelads;
                    tacset.taccode[i].opd2.optype=OPnull;
                    tacset.taccode[i].rst.optype=OPnull;
                }
            }
            else if(curcode.rst.optype==OPconstint){
                if(curcode.rst.data.constint){
                    tacset.taccode[i].irop=IRgoto;
                    tacset.taccode[i].opd2.optype=OPnull;
                    tacset.taccode[i].rst.optype=OPnull;
                }
                else{
                    tacset.taccode[i].irop=IRgoto;
                    tacset.taccode[i].opd1.data.labelads=tacset.taccode[i].opd2.data.labelads;
                    tacset.taccode[i].opd2.optype=OPnull;
                    tacset.taccode[i].rst.optype=OPnull;
                }
            }
        }
        else if(curcode.irop==IRmov){
            if(curcode.opd1.optype==OPconstfloat || curcode.opd1.optype==OPconstint){
                replacing_wholetac(i+1,end,curcode.opd1,curcode.rst);
            }
        }
        else if(curcode.irop==IRstore){
            if(curcode.opd1.optype==OPvar && curcode.opd2.optype==OPnull){
                if(curcode.rst.optype==OPconstfloat || curcode.rst.optype==OPconstint){
                    replace_load(i+1,end,curcode.rst,curcode.opd1);
                }
            }
        }
    }
}

void const_folding(){//仅替换，删除交给ddc
    for(int i=0;i<roughbb.funcnum;i++){
        CFG *cfg=roughbb.funcsymbolset[i]->infor.func.funcfg;
        for(int j=0;j<cfg->blocknum;j++){
            int begin=cfg->bblock[j].startcode;
            int end=cfg->bblock[j].endcode;
            folding_wholecfg(cfg,begin,end);
        }
    }
}