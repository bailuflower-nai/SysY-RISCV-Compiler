#include "Tac_action.h"

extern Symbolset symbolset;

int vregidx=0;
int localidx=0;
Label label;//辅助查找表,在这里存放每个label的开始时机
Tacset tacset;
int curbreaklabel=0;
int curcontinuelabel=0;//注意嵌套形式的while，需要时刻备份

IRoperand Tac_traversal_function(ASTNode *head);

IRoperand arrayads(ASTNode *head,Symbol tempsymbol,int depth){//用来计算数组元素地址
    if(!head)return constint(0);//应该用不到
    int byte=bytesize(tempsymbol);
    IRoperand curdim=Tac_traversal_function(head);
    if(head->bro==NULL){
        int index=1;
        for(int i=depth+1;i<tempsymbol.type.ndim;i++){
            index*=tempsymbol.type.dim[i];
        }
        IRoperand rst=new_vreg();
        rst.regtype=regint;
        emit(IRmul,curdim,constint(index*byte),rst);
        return rst;
    }
    else{
        IRoperand nextdim=arrayads(head->bro,tempsymbol,depth+1);
        int index=1;
        for(int i=depth+1;i<tempsymbol.type.ndim;i++){
            index*=tempsymbol.type.dim[i];
        }
        IRoperand curoffset=new_vreg();
        curoffset.regtype=regint;
        emit(IRmul,curdim,constint(index*byte),curoffset);
        IRoperand rst=new_vreg();
        rst.regtype=regint;
        emit(IRadd,curoffset,nextdim,rst);
        return rst;
    }
}

ASTNode* emit_forarray(Symbol declsymbol,ASTNode *head,int depth,int *offset,int ads){//用来处理数组的声明，需要利用初始化器结构
    int byte=bytesize(declsymbol);
    if(depth==declsymbol.type.ndim){//0填充
        emit(IRstore,varopd(ads),constint((*offset)*byte),constint(0));
        (*offset)++;
        return NULL;
    }
    int cur_size=declsymbol.type.dim[depth];
    ASTNode *temp=(head && head->nodetype==Initlist)?head->child:head;
    for(int i=0;i<cur_size;i++){
        if(temp){
            if(depth==declsymbol.type.ndim-1){//表达式层面
                IRoperand tempnum;
                if(temp->nodetype==Intlit)tempnum=constint(temp->nodedata.intlit.constint);
                else if(temp->nodetype==Floatlit)tempnum=constfloat(temp->nodedata.floatlit.constfloat);
                else tempnum=Tac_traversal_function(temp);
                emit(IRstore,varopd(ads),constint((*offset)*byte),tempnum);
                (*offset)++;
                temp=temp->bro;
            }
            else{
                temp=emit_forarray(declsymbol,temp,depth+1,offset,ads);
            }
        }
        else{
            temp=emit_forarray(declsymbol,NULL,depth+1,offset,ads);
        }
    } 

    if(head && head->nodetype==Initlist){
        return head->bro;
    }
    else return temp;
}

void systemfun_param(ASTNode *head){
    char *temp=head->nodedata.funcall.funcname->nodedata.lval.lvalname;
    if(!strcmp(temp,"getint") || !strcmp(temp,"getch") || !strcmp(temp,"getfloat") ||
       !strcmp(temp,"starttime") || !strcmp(temp,"stoptime"))return;
    if(!strcmp(temp,"getarray") || !strcmp(temp,"getfarray")){
        int ads=head->child->nodedata.lval.definition;
        Symbol tempsymbol=symbolset.sets[ads];
        IRoperand off=arrayads(head->child->nodedata.lval.dim,tempsymbol,0);
        IRoperand arrayvarads=new_vreg();
        arrayvarads.regtype=regint;
        emit(IRads,varopd(ads),off,arrayvarads);
        emit(IRarg,arrayvarads,emptyopd(),emptyopd());
    }

    if(!strcmp(temp,"putint") || !strcmp(temp,"putfloat") || !strcmp(temp,"putch")){
        IRoperand var=Tac_traversal_function(head->child);
        emit(IRarg,var,emptyopd(),emptyopd());
    }

    if(!strcmp(temp,"putarray") || !strcmp(temp,"putfarray")){
        IRoperand var=Tac_traversal_function(head->child);
        emit(IRarg,var,emptyopd(),emptyopd());
        ASTNode *tempnode=head->child->bro;
        int ads=tempnode->nodedata.lval.definition;
        Symbol tempsymbol=symbolset.sets[ads];
        IRoperand off=arrayads(tempnode->nodedata.lval.dim,tempsymbol,0);
        IRoperand arrayvarads=new_vreg();
        arrayvarads.regtype=regint;
        emit(IRads,varopd(ads),off,arrayvarads);
        emit(IRarg,arrayvarads,emptyopd(),emptyopd());
    }
}

IRoperand Tac_traversal_function(ASTNode *head){
    if(!head)return emptyopd();//没有了保护器，必须在最开始返回
    if(head->nodetype==Block){
        ASTNode *temp=head->child;
        int ifreach=0;
        while(temp){
            if(ifreach){//考虑到return后还有语句的不合规代码
                temp=temp->bro;
                continue;
            }
            Tac_traversal_function(temp);
            if(tacset.codenum){
                Tac temptac=tacset.taccode[tacset.codenum-1];
                if(temptac.irop==IRreturn || temptac.irop==IRgoto)ifreach=1;
            }
            temp=temp->bro;
        }
    }

    if(head->nodetype==Ifstmt){
        if(!head->nodedata.ifstmt.ifblock && !head->nodedata.ifstmt.elseblock){//也就是说这是个没用的if
            //但需要警惕的是，它在条件里调用了函数，改变了全局变量，所以保守不删除
        }
        IRoperand tempop=Tac_traversal_function(head->nodedata.ifstmt.condexp);
        if(tempop.optype==OPconstfloat || (tempop.optype==OPreg && tempop.regtype==regfloat)){
            IRoperand rst=new_vreg();
            rst.regtype=regint;
            emit(IRnequal,tempop,constfloat(0.0),rst);
            tempop=rst;
        }
        int iflabel=new_label();
        if(head->nodedata.ifstmt.elseblock){
            int elselabel=new_label();
            int endlabel=new_label();
            emit(IRbr,labelopd(iflabel),labelopd(elselabel),tempop);
            emit(IRlabel,labelopd(iflabel),emptyopd(),emptyopd());
            Tac_traversal_function(head->nodedata.ifstmt.ifblock);
            int lastcode=tacset.codenum-1;
            if(tacset.taccode[lastcode].irop!=IRreturn && tacset.taccode[lastcode].irop!=IRgoto)emit(IRgoto,labelopd(endlabel),emptyopd(),emptyopd());
            emit(IRlabel,labelopd(elselabel),emptyopd(),emptyopd());
            Tac_traversal_function(head->nodedata.ifstmt.elseblock);
            emit(IRlabel,labelopd(endlabel),emptyopd(),emptyopd());
        }
        else{
            int endlabel=new_label();
            emit(IRbr,labelopd(iflabel),labelopd(endlabel),tempop);
            emit(IRlabel,labelopd(iflabel),emptyopd(),emptyopd());
            if(head->nodedata.ifstmt.ifblock)Tac_traversal_function(head->nodedata.ifstmt.ifblock);
            emit(IRlabel,labelopd(endlabel),emptyopd(),emptyopd());
        }
    }

    if(head->nodetype==Whilestmt){
        int condlabel=new_label();
        emit(IRlabel,labelopd(condlabel),emptyopd(),emptyopd());
        IRoperand tempop=Tac_traversal_function(head->nodedata.whilestmt.condexp);
        if(tempop.optype==OPconstfloat || (tempop.optype==OPreg && tempop.regtype==regfloat)){
            IRoperand rst=new_vreg();
            rst.regtype=regint;
            emit(IRnequal,tempop,constfloat(0.0),rst);
            tempop=rst;
        }
        int whilelabel=new_label();
        int endlabel=new_label();
        int savecon=curcontinuelabel;
        int savebre=curbreaklabel;
        curbreaklabel=endlabel;
        curcontinuelabel=condlabel;
        emit(IRbr,labelopd(whilelabel),labelopd(endlabel),tempop);
        emit(IRlabel,labelopd(whilelabel),emptyopd(),emptyopd());
        Tac_traversal_function(head->nodedata.whilestmt.whileblock);

        curbreaklabel=savebre;
        curcontinuelabel=savecon;//刷新
        int lastcode=tacset.codenum-1;
        if(tacset.taccode[lastcode].irop!=IRgoto)emit(IRgoto,labelopd(condlabel),emptyopd(),emptyopd());
        emit(IRlabel,labelopd(endlabel),emptyopd(),emptyopd());
    }

    if(head->nodetype==Continuestmt){
        emit(IRgoto,labelopd(curcontinuelabel),emptyopd(),emptyopd());
        return emptyopd();
    }

    if(head->nodetype==Breakstmt){
        emit(IRgoto,labelopd(curbreaklabel),emptyopd(),emptyopd());
        return emptyopd();
    }

    if(head->nodetype==Declstmt){//基本信息都在符号表里，这里只是个容器
        ASTNode *temp=head->child;
        while(temp){
            Tac_traversal_function(temp);
            temp=temp->bro;
        }
    }

    if(head->nodetype==Decl){
        int declads=head->nodedata.decl.symbolads;
        symbolset.sets[declads].infor.var.ifglobal=false;
        symbolset.sets[declads].infor.var.localid=localidx++;
        if(head->nodedata.decl.init){
            if(head->nodedata.decl.dim){
                bool ifzero=false;
                if(head->nodedata.decl.init->nodetype==Initlist){
                    if(head->nodedata.decl.init->child==NULL)ifzero=true;
                }
                int totalsize=1;
                for(int i=0;i<symbolset.sets[declads].type.ndim;i++)totalsize*=symbolset.sets[declads].type.dim[i];
                totalsize*=4;
                if(ifzero && totalsize>256){
                    IRoperand base=varopd(declads);
                    IRoperand size=constint(totalsize);
                    emit(IRmemset,base,size,emptyopd());
                } 
                else{
                    int offset=0;
                    emit_forarray(symbolset.sets[head->nodedata.decl.symbolads],head->nodedata.decl.init,0,&offset,declads);
                }
            }
            else{
                IRoperand tempinit=Tac_traversal_function(head->nodedata.decl.init->child);//exp,lval
                if(symbolset.sets[declads].type.ifconst && !symbolset.sets[declads].type.ndim){
                    IRoperand constdecl;
                    constdecl.optype=OPvar;
                    constdecl.data.symbolads=declads;
                    emit(IRstore,constdecl,emptyopd(),tempinit);
                }
                else emit(IRstore,varopd(declads),emptyopd(),tempinit);//store
            }
        }
    }

    if(head->nodetype==Lval){//返回确切值
        // if(head->nodetype==Lval && head->nodedata.lval.dim != NULL){
        //     printf("Lval arrays: name=%s, definition=%d, symname=%s\n",
        //         head->nodedata.lval.lvalname,
        //         head->nodedata.lval.definition,
        //         symbolset.sets[head->nodedata.lval.definition].symname);
        // }
        if(head->nodedata.lval.dim){
            IRoperand offset=arrayads(head->nodedata.lval.dim,symbolset.sets[head->nodedata.lval.definition],0);
            IRoperand ads=new_vreg();
            ads.regtype=regint;
            ads.adstype=symbolset.sets[head->nodedata.lval.definition].type.base==Sint?adsint:adsfloat;
            if(symbolset.sets[head->nodedata.lval.definition].infor.var.isparam){
                IRoperand paramarray=new_vreg();
                paramarray.regtype=regint;
                paramarray.adstype=symbolset.sets[head->nodedata.lval.definition].type.base==Sint?adsint:adsfloat;
                emit(IRload,varopd(head->nodedata.lval.definition),emptyopd(),paramarray);
                emit(IRads,paramarray,offset,ads);
            }
            else emit(IRads,varopd(head->nodedata.lval.definition),offset,ads);
            IRoperand val=new_vreg();
            val.regtype=(symbolset.sets[head->nodedata.lval.definition].type.base==Sint)?regint:regfloat;
            emit(IRload,ads,emptyopd(),val);
            return val;
        }
        IRoperand temp=varopd(head->nodedata.lval.definition);

        if(temp.optype==OPconstfloat || temp.optype==OPconstint)return temp;//认为是常量
        IRoperand val=new_vreg();
        val.regtype=(symbolset.sets[head->nodedata.lval.definition].type.base==Sint)?regint:regfloat;
        emit(IRload,temp,emptyopd(),val);//可以发现。即使是符号表里的变量，参与计算是也是用vreg的形式
        return val;
        
    }

    if(head->nodetype==Assignexp){
        IRoperand temprval=Tac_traversal_function(head->nodedata.assignexp.rval);
        if(head->nodedata.assignexp.lval->nodedata.lval.dim){//数组
            IRoperand ads=arrayads(head->nodedata.assignexp.lval->nodedata.lval.dim,symbolset.sets[head->nodedata.assignexp.lval->nodedata.lval.definition],0);
            IRoperand base;
            if(symbolset.sets[head->nodedata.assignexp.lval->nodedata.lval.definition].infor.var.isparam){
                base=new_vreg();
                base.regtype=regint;
                emit(IRload,varopd(head->nodedata.assignexp.lval->nodedata.lval.definition),emptyopd(),base);
            }
            else base=varopd(head->nodedata.assignexp.lval->nodedata.lval.definition);
            IRoperand tempreg=new_vreg();
            tempreg.regtype=regint;
            tempreg.adstype=symbolset.sets[head->nodedata.assignexp.lval->nodedata.lval.definition].type.base==Sint?adsint:adsfloat;
            emit(IRads,base,ads,tempreg);
            emit(IRstore,tempreg,emptyopd(),temprval);
        }
        else{
            IRoperand templval=varopd(head->nodedata.assignexp.lval->nodedata.lval.definition);
            emit(IRstore,templval,emptyopd(),temprval);
        }

        return temprval;
    }

    if(head->nodetype==Addexp){//这里主要是返回求值
        if(!strcmp(head->nodedata.addexp.op,"+")){//防止深度递归
            ASTNode *curnode=head;
            ASTNode **rightnode=NULL;
            int capacity=0,count=0;
            while(curnode->nodetype==Addexp && !strcmp(curnode->nodedata.addexp.op,"+")){
                if(count>=capacity){
                    capacity=(capacity==0)?16:capacity*2;
                    rightnode=realloc(rightnode,sizeof(ASTNode*)*capacity);
                }
                rightnode[count++]=curnode->nodedata.addexp.rexp;
                curnode=curnode->nodedata.addexp.lexp;
            }
            IRoperand result=Tac_traversal_function(curnode);
            for(int i=count-1;i>=0;i--){
                IRoperand rhs=Tac_traversal_function(rightnode[i]);
                IRoperand rst=new_vreg();
                rst.regtype=(result.regtype==regfloat || rhs.regtype==regfloat) ? regfloat:regint;
                emit(IRadd,result,rhs,rst);
                result=rst;
            }
            free(rightnode);
            return result;
        }
        IRoperand exp1=Tac_traversal_function(head->nodedata.addexp.lexp);
        IRoperand exp2=Tac_traversal_function(head->nodedata.addexp.rexp);
        IRoperand rst=new_vreg();
        rst.regtype=regint;
        if(!strcmp(head->nodedata.addexp.op,"+")){
            if((exp1.optype==OPconstfloat || (exp1.optype==OPreg && exp1.regtype==regfloat)) || 
               (exp2.optype==OPconstfloat || (exp2.optype==OPreg && exp2.regtype==regfloat)))rst.regtype=regfloat;
            emit(IRadd,exp1,exp2,rst);
        }
        else{
            if((exp1.optype==OPconstfloat || (exp1.optype==OPreg && exp1.regtype==regfloat)) || 
               (exp2.optype==OPconstfloat || (exp2.optype==OPreg && exp2.regtype==regfloat)))rst.regtype=regfloat;
            emit(IRsub,exp1,exp2,rst);
        }
        return rst;
    }

    if(head->nodetype==Multexp){
        IRoperand exp1=Tac_traversal_function(head->nodedata.multexp.lexp);
        IRoperand exp2=Tac_traversal_function(head->nodedata.multexp.rexp);
        IRoperand rst=new_vreg();
        rst.regtype=regint;
        if(!strcmp(head->nodedata.multexp.op,"*")){
            if((exp1.optype==OPconstfloat || (exp1.optype==OPreg && exp1.regtype==regfloat)) || 
               (exp2.optype==OPconstfloat || (exp2.optype==OPreg && exp2.regtype==regfloat)))rst.regtype=regfloat;
            emit(IRmul,exp1,exp2,rst);
        }
        else if(!strcmp(head->nodedata.multexp.op,"/")){
            if((exp1.optype==OPconstfloat || (exp1.optype==OPreg && exp1.regtype==regfloat)) || 
               (exp2.optype==OPconstfloat || (exp2.optype==OPreg && exp2.regtype==regfloat)))rst.regtype=regfloat;
            emit(IRdiv,exp1,exp2,rst);
        }
        else{
            emit(IRmod,exp1,exp2,rst);
        }
        return rst;
    }

    if(head->nodetype==Eqexp){
        IRoperand exp1=Tac_traversal_function(head->nodedata.eqexp.lexp);
        IRoperand exp2=Tac_traversal_function(head->nodedata.eqexp.rexp);
        IRoperand rst=new_vreg();
        rst.regtype=regint;
        if(!strcmp(head->nodedata.eqexp.op,"==")){
            emit(IRequal,exp1,exp2,rst);
        }
        else if(!strcmp(head->nodedata.eqexp.op,"!=")){
            emit(IRnequal,exp1,exp2,rst);
        }
        return rst;
    }

    if(head->nodetype==Relexp){
        IRoperand exp1=Tac_traversal_function(head->nodedata.relexp.lexp);
        IRoperand exp2=Tac_traversal_function(head->nodedata.relexp.rexp);
        IRoperand rst=new_vreg();
        rst.regtype=regint;
        if(!strcmp(head->nodedata.relexp.op,"<"))emit(IRless,exp1,exp2,rst);
        else if(!strcmp(head->nodedata.relexp.op,">"))emit(IRmore,exp1,exp2,rst);
        else if(!strcmp(head->nodedata.relexp.op,"<="))emit(IRlequal,exp1,exp2,rst);
        else if(!strcmp(head->nodedata.relexp.op,">="))emit(IRmequal,exp1,exp2,rst);
        return rst;
    }

    if(head->nodetype==Lorexp){//一个对即可
        // IRoperand exp1=Tac_traversal_function(head->nodedata.lorexp.lexp);
        // IRoperand cond=new_vreg();
        IRoperand cond=Tac_traversal_function(head->nodedata.lorexp.lexp);
        if(cond.optype==OPconstfloat || (cond.optype==OPreg && cond.regtype==regfloat)){
            IRoperand rst=new_vreg();
            rst.regtype=regint;
            emit(IRnequal,cond,constfloat(0.0),rst);
            cond=rst;
        }
        IRoperand result=new_vreg();
        result.regtype=regint;
        // emit(IRnequal,exp1,constint(0),cond);
        int truelabel=new_label();
        int falselabel=new_label();
        int endlabel=new_label();

        emit(IRbr,labelopd(truelabel),labelopd(falselabel),cond);

        emit(IRlabel,labelopd(falselabel),emptyopd(),emptyopd());
        IRoperand exp2=Tac_traversal_function(head->nodedata.lorexp.rexp);
        if(exp2.optype==OPconstfloat || (exp2.optype==OPreg && exp2.regtype==regfloat)){
            IRoperand rst=new_vreg();
            rst.regtype=regint;
            emit(IRnequal,exp2,constfloat(0.0),rst);
            exp2=rst;
        }
        emit(IRmov,exp2,emptyopd(),result);//依赖表达式2
        emit(IRgoto,labelopd(endlabel),emptyopd(),emptyopd());

        emit(IRlabel,labelopd(truelabel),emptyopd(),emptyopd());//第一个真直接标真
        emit(IRmov,constint(1),emptyopd(),result);//最终结果要转化为布尔值

        emit(IRlabel,labelopd(endlabel),emptyopd(),emptyopd());
        return result;
    }

    if(head->nodetype==Landexp){//一个错就全错
        IRoperand cond=Tac_traversal_function(head->nodedata.landexp.lexp);
        if(cond.optype==OPconstfloat || (cond.optype==OPreg && cond.regtype==regfloat)){
            IRoperand rst=new_vreg();
            rst.regtype=regint;
            emit(IRnequal,cond,constfloat(0.0),rst);
            cond=rst;
        }
        IRoperand rst=new_vreg();
        rst.regtype=regint;
        // emit(IRequal,exp1,constint(0),cond);
        int falselabel=new_label();
        int truelabel=new_label();
        int endlabel=new_label();

        emit(IRbr,labelopd(truelabel),labelopd(falselabel),cond);
        emit(IRlabel,labelopd(truelabel),emptyopd(),emptyopd());

        IRoperand exp2=Tac_traversal_function(head->nodedata.landexp.rexp);
        if(exp2.optype==OPconstfloat || (exp2.optype==OPreg && exp2.regtype==regfloat)){
            IRoperand rst=new_vreg();
            rst.regtype=regint;
            emit(IRnequal,exp2,constfloat(0.0),rst);
            exp2=rst;
        }
        emit(IRmov,exp2,emptyopd(),rst);
        emit(IRgoto,labelopd(endlabel),emptyopd(),emptyopd());

        emit(IRlabel,labelopd(falselabel),emptyopd(),emptyopd());
        emit(IRmov,constint(0),emptyopd(),rst);
        
        emit(IRlabel,labelopd(endlabel),emptyopd(),emptyopd());
        return rst;
    }

    if(head->nodetype==Unaryexp){
        IRoperand exp=Tac_traversal_function(head->child);
        if(!strcmp(head->nodedata.unaryexp.op,"+"))return exp;
        else if(!strcmp(head->nodedata.unaryexp.op,"-")){
            IRoperand rst=new_vreg();
            if(exp.optype==OPreg)rst.regtype=exp.regtype;
            else if(exp.optype==OPconstfloat)rst.regtype=regfloat;
            else if(exp.optype==OPconstint)rst.regtype=regint;
            emit(IRsub,constint(0),exp,rst);
            return rst;
        }
        else if(!strcmp(head->nodedata.unaryexp.op,"!")){
            IRoperand rst=new_vreg();
            rst.regtype=regint;
            emit(IRequal,exp,constint(0),rst);
            return rst;
        }
    }

    if(head->nodetype==Intlit)return constint(head->nodedata.intlit.constint);
    if(head->nodetype==Floatlit)return constfloat(head->nodedata.floatlit.constfloat);

    if(head->nodetype==Funcall){
        if(issys(head->nodedata.funcall.funcname->nodedata.lval.lvalname)){
            int funlabel=symbolset.sets[head->nodedata.funcall.funcname->nodedata.lval.definition].infor.func.funclabel;
            int funcsymbol=head->nodedata.funcall.funcname->nodedata.lval.definition;
            systemfun_param(head);
            IRoperand returnval=new_vreg();
            if(returnval.optype==OPreg){
            returnval.regtype=(symbolset.sets[funcsymbol].type.base==Sint)?regint:(symbolset.sets[funcsymbol].type.base==Sfloat)?regfloat:regvoid;
        }
            emit(IRcall,labelopd(funlabel),emptyopd(),returnval);
            return returnval;
        }

        int funcsymbol=head->nodedata.funcall.funcname->nodedata.lval.definition;
        int funclabel=symbolset.sets[funcsymbol].infor.func.funclabel;

        ASTNode *argset=head->child;
        int index=0;
        while(argset){
            int paramads=symbolset.sets[funcsymbol].infor.func.fparamset[index++];
            if(symbolset.sets[paramads].type.dim){
                int offset=0;
                IRoperand off=argset->nodedata.lval.dim?
                arrayads(argset->nodedata.lval.dim,symbolset.sets[argset->nodedata.lval.definition],0):constint(0);
                IRoperand arrayvar=new_vreg();
                arrayvar.regtype=regint;
                emit(IRads,varopd(argset->nodedata.lval.definition),off,arrayvar);
                emit(IRarg,arrayvar,emptyopd(),emptyopd());
                argset=argset->bro;
            }
            else{
                IRoperand temp=Tac_traversal_function(argset);
                emit(IRarg,temp,emptyopd(),emptyopd());
                argset=argset->bro;
            }
        }
        IRoperand returnval=new_vreg();
        if(returnval.optype==OPreg){
            returnval.regtype=(symbolset.sets[funcsymbol].type.base==Sint)?regint:(symbolset.sets[funcsymbol].type.base==Sfloat)?regfloat:regvoid;
        }
        emit(IRcall,labelopd(funclabel),emptyopd(),returnval);
        return returnval;
    }

    if(head->nodetype==Returnstmt){
        IRoperand returnstmt=emptyopd();
        if(head->child)returnstmt=Tac_traversal_function(head->child);
        emit(IRreturn,returnstmt,emptyopd(),emptyopd());

        return returnstmt;
    }
    
    return emptyopd();
}


IRoperand Tac_traversal_compunit(ASTNode *head){//仅处理声明，定义和初始化(全局)
    if(head->nodetype==Compunit){
        int templabel=new_label();
        emit(IRlabel,labelopd(templabel),emptyopd(),emptyopd());
        ASTNode *temp=head->child;
        while(temp){
            Tac_traversal_compunit(temp);
            temp=temp->bro;
        }
    }

    if(head->nodetype==Declstmt){
        ASTNode *temp=head->child;
        while(temp){
            Tac_traversal_compunit(temp);
            temp=temp->bro;
        }
    }

    if(head->nodetype==Decl){//补充全局变量符号表初始化条目的缺失
        Symbol *tempsymbol=&(symbolset.sets[head->nodedata.decl.symbolads]);
        //printf("re-evaluating global %s, type.base=%d\n", tempsymbol->symname, tempsymbol->type.base);
        tempsymbol->infor.var.ifglobal=true;
        if(head->nodedata.decl.init){
            tempsymbol->infor.var.inited=true;
            if(tempsymbol->type.ndim){//全局变量的数组初始化
                int volume=1;
                for(int i=0;i<tempsymbol->type.ndim;i++)volume*=tempsymbol->type.dim[i];//计算内存
                if(tempsymbol->type.base==Sint){
                    tempsymbol->infor.var.intarray=(int*)calloc(volume,sizeof(int));
                    // memset(tempsymbol->infor.var.intarray,0,sizeof(int)*volume);//先记录那些默认为零的
                    ASTNode *tempinit=head->nodedata.decl.init;//initlist结点，child挂表达式
                    int index=0;
                    Initfunction_int(tempsymbol,tempinit,0,&index);
                }
                else{//float
                    tempsymbol->infor.var.floatarray=(float*)calloc(volume,sizeof(float));
                    // for(int i=0;i<volume;i++)tempsymbol->infor.var.floatarray[i]=0.0f;
                    ASTNode *tempinit=head->nodedata.decl.init;
                    int index=0;
                    Initfunction_float(tempsymbol,tempinit,0,&index);
                }
            }
            // else{
            //     if(head->nodedata.decl.init){
            //         if(tempsymbol->type.base==Sint){
            //             tempsymbol->infor.var.constint=(int)tac_calculate_int(head->nodedata.decl.init->child);
            //         }
            //         else{
            //             tempsymbol->infor.var.constfloat=tac_calculate_float(head->nodedata.decl.init->child);
            //         }
            //     }
            // }
        }
    }

    if(head->nodetype==Funcdef){
        int curregsave=vregidx;
        int curlocalidx=localidx;
        vregidx=0;
        localidx=0;
        int templabel=new_label();
        symbolset.sets[head->nodedata.funcdef.definition].infor.func.funclabel=templabel;
        emit(IRlabel,labelopd(templabel),emptyopd(),emptyopd());//也就是说，在进入func之前，一定会有一个label,所以licm的while前驱是一定存在的

        ASTNode *temp=head->nodedata.funcdef.fparam->child;
        int param=0;
        while(temp){//temp是declstmt结点
            ASTNode *declnode=temp->child;
            int declads=declnode->nodedata.decl.symbolads;
            IRoperand paramvar=new_vreg();
            paramvar.regtype=(symbolset.sets[declads].type.base==Sint || symbolset.sets[declads].type.ndim)?regint:regfloat;
            emit(IRparam,constint(param++),emptyopd(),paramvar);//实参传入入口，前n个寄存器
            symbolset.sets[declads].infor.var.ifglobal=false;
            symbolset.sets[declads].infor.var.localid=localidx++;//数组元素要注意可能会在函数中改变值
            if(declnode->nodedata.decl.dim){
                // IRoperand array=new_vreg();
                // emit(IRads,varopd(declads),constint(0),array);
                // emit(IRstore,array,emptyopd(),paramvar);
            }
            
            else emit(IRstore,varopd(declads),emptyopd(),paramvar);
            temp=temp->bro;
        }
        temp=head->child;//block
        if(temp)Tac_traversal_function(temp);
        if(!strcmp(head->nodedata.funcdef.functype,"void"))emit(IRreturn,emptyopd(),emptyopd(),emptyopd());

        symbolset.sets[head->nodedata.funcdef.definition].infor.func.vregnum=vregidx;
        symbolset.sets[head->nodedata.funcdef.definition].infor.func.localnum=localidx;
        localidx=curlocalidx;
        vregidx=curregsave;
    }

    return emptyopd();
}

void Generate_tac(ASTNode *ASTfile){
    Inittac();
    Initlabel();

    Tac_traversal_compunit(ASTfile);
}