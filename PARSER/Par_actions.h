#ifndef Par_actions
#define Par_actions

#include "Basic_datastructure.h"
TokenType look();
TokenType lookahead();
TokenType lookahead2();
Token advance();
char *matchfunc();
char *matchdecl();
char *matchopadd();
char *matchopmult();
char *matchoprel();
char *matchopeq();
void skip_until(TokenType tokentype);

#endif