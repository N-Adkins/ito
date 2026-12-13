/*
 * ito grammar 
 * verify with: bison -Wcounterexamples -Werror -o /dev/null grammar.y
 *
 * lexer should insert ';' at newline/EOF after:
 *   IDENT INT FLOAT STRING true false null ) ] } ? return yield break continue
 *
 * this rule is pretty much stolen from go
 */

%token IDENT INT FLOAT STRING
%token KW_IMPORT KW_AS KW_CONST KW_STRUCT KW_ENUM KW_PROC KW_THREAD
%token KW_IF KW_ELSE KW_WHILE KW_FOR KW_IN KW_MATCH
%token KW_RETURN KW_YIELD KW_BREAK KW_CONTINUE KW_DEFER
%token KW_RACE KW_JOIN KW_SPAWN KW_AWAIT
%token KW_TRUE KW_FALSE KW_NULL
%token COLON_EQ ARROW PLUS_EQ MINUS_EQ STAR_EQ SLASH_EQ
%token EQ_EQ BANG_EQ LT_EQ GT_EQ AND_AND OR_OR

%left OR_OR
%left AND_AND
%left EQ_EQ BANG_EQ
%left '<' LT_EQ '>' GT_EQ
%left '+' '-'
%left '*' '/' '%'
%right UNARY

%%

program
    : opt_terms decl_list
    ;

opt_terms
    : /* empty */
    | opt_terms ';'
    ;

decl_list
    : /* empty */
    | decl_list decl opt_terms
    ;

decl
    : import_decl
    | const_decl
    | struct_decl
    | enum_decl
    | proc_decl
    | thread_decl
    ;

import_decl
    : KW_IMPORT import_path ';'
    | KW_IMPORT import_path '{' opt_terms import_items '}' ';'
    ;

import_path
    : IDENT
    | import_path '.' IDENT
    ;

import_items
    : /* empty */
    | import_item
    | import_item ',' opt_terms import_items
    ;

import_item
    : IDENT
    | IDENT KW_AS IDENT
    ;

const_decl
    : KW_CONST IDENT ':' type '=' expr ';'
    | KW_CONST IDENT '=' expr ';'
    ;

struct_decl
    : KW_STRUCT IDENT '{' opt_terms struct_fields '}' ';'
    ;

struct_fields
    : /* empty */
    | struct_fields struct_field field_sep
    ;

field_sep
    : ';' opt_terms
    | ',' opt_terms
    ;

struct_field
    : IDENT ':' type
    | IDENT ':' type '=' expr
    ;

enum_decl
    : KW_ENUM IDENT '{' opt_terms enum_variants '}' ';'
    ;

enum_variants
    : /* empty */
    | enum_variant
    | enum_variant variant_sep enum_variants
    ;

variant_sep
    : ',' opt_terms
    | ';' opt_terms
    ;

enum_variant
    : IDENT
    | IDENT '(' variant_payload ')'
    ;

variant_payload
    : type_list
    | named_payload_list
    ;

type_list
    : type
    | type_list ',' type
    ;

named_payload_list
    : IDENT ':' type
    | named_payload_list ',' IDENT ':' type
    ;

proc_decl
    : KW_PROC IDENT '(' param_list ')' opt_ret_type block ';'
    ;

thread_decl
    : KW_THREAD IDENT '(' param_list ')' opt_ret_type block ';'
    ;

param_list
    : /* empty */
    | params
    ;

params
    : param
    | params ',' param
    ;

param
    : IDENT ':' type
    ;

opt_ret_type
    : /* empty */
    | type
    | '(' type_list ')'
    ;

type
    : base_type
    | type '?'
    ;

base_type
    : IDENT
    | '[' type ']'
    ;

block
    : '{' opt_terms '}'
    | '{' opt_terms stmt_list '}'
    ;

stmt_list
    : stmt opt_terms
    | stmt_list stmt opt_terms
    ;

stmt
    : var_decl ';'
    | assign_stmt ';'
    | expr_stmt ';'
    | if_stmt ';'
    | while_stmt ';'
    | for_stmt ';'
    | match_stmt ';'
    | KW_RETURN ';'
    | KW_RETURN expr_list ';'
    | KW_YIELD ';'
    | KW_YIELD expr ';'
    | KW_BREAK ';'
    | KW_CONTINUE ';'
    | KW_DEFER block ';'
    | block ';'
    ;

var_decl
    : typed_var_list '=' expr_list
    | typed_var_list
    ;

typed_var_list
    : IDENT ':' type
    | typed_var_list ',' IDENT ':' type
    ;

/*
 * this will be enforced by sema:
 * lhs of := must be idents
 * lhs of = must be assignable lvalues
 * multi-return calls must be destructured here (or forwarded directly through return / call arguments)
 */
assign_stmt
    : postfix_no_brace compound_assign_op expr
    | postfix_list COLON_EQ expr_list
    | postfix_list '=' expr_list
    ;

compound_assign_op
    : PLUS_EQ
    | MINUS_EQ
    | STAR_EQ
    | SLASH_EQ
    ;

postfix_list
    : postfix_no_brace
    | postfix_list ',' postfix_no_brace
    ;

expr_stmt
    : expr_no_brace
    ;

if_stmt
    : KW_IF expr block opt_else
    | KW_IF IDENT COLON_EQ expr block opt_else
    ;

opt_else
    : /* empty */
    | KW_ELSE block
    | KW_ELSE if_stmt
    ;

while_stmt
    : KW_WHILE expr block
    | KW_WHILE IDENT COLON_EQ expr block
    ;

for_stmt
    : KW_FOR IDENT KW_IN expr block
    ;

match_stmt
    : KW_MATCH expr '{' opt_terms match_arms '}'
    ;

match_arms
    : /* empty */
    | match_arms match_arm arm_sep
    ;

arm_sep
    : ',' opt_terms
    | ';' opt_terms
    ;

match_arm
    : pattern ARROW expr_no_brace
    | pattern ARROW block
    ;

pattern
    : IDENT
    | IDENT '.' IDENT
    | IDENT '.' IDENT '(' pattern_bindings ')'
    | INT
    | STRING
    | KW_TRUE
    | KW_FALSE
    | KW_NULL
    ;

pattern_bindings
    : IDENT
    | pattern_bindings ',' IDENT
    ;

expr
    : expr OR_OR expr
    | expr AND_AND expr
    | expr EQ_EQ expr
    | expr BANG_EQ expr
    | expr '<' expr
    | expr LT_EQ expr
    | expr '>' expr
    | expr GT_EQ expr
    | expr '+' expr
    | expr '-' expr
    | expr '*' expr
    | expr '/' expr
    | expr '%' expr
    | '!' expr %prec UNARY
    | '-' expr %prec UNARY
    | KW_SPAWN expr %prec UNARY
    | KW_AWAIT expr %prec UNARY
    | postfix_expr
    ;

expr_no_brace
    : expr_no_brace OR_OR expr
    | expr_no_brace AND_AND expr
    | expr_no_brace EQ_EQ expr
    | expr_no_brace BANG_EQ expr
    | expr_no_brace '<' expr
    | expr_no_brace LT_EQ expr
    | expr_no_brace '>' expr
    | expr_no_brace GT_EQ expr
    | expr_no_brace '+' expr
    | expr_no_brace '-' expr
    | expr_no_brace '*' expr
    | expr_no_brace '/' expr
    | expr_no_brace '%' expr
    | '!' expr %prec UNARY
    | '-' expr %prec UNARY
    | KW_SPAWN expr %prec UNARY
    | KW_AWAIT expr %prec UNARY
    | postfix_no_brace
    ;

postfix_expr
    : primary_expr
    | postfix_expr '(' arg_list ')'
    | postfix_expr '[' expr ']'
    | postfix_expr '.' IDENT
    ;

postfix_no_brace
    : primary_no_brace
    | postfix_no_brace '(' arg_list ')'
    | postfix_no_brace '[' expr ']'
    | postfix_no_brace '.' IDENT
    ;

arg_list
    : /* empty */
    | expr_list
    ;

expr_list
    : expr
    | expr_list ',' expr
    ;

primary_expr
    : primary_no_brace
    | struct_lit
    ;

primary_no_brace
    : IDENT
    | INT
    | FLOAT
    | STRING
    | KW_TRUE
    | KW_FALSE
    | KW_NULL
    | '(' expr ')'
    | array_lit
    | KW_JOIN block
    | KW_RACE block
    | KW_RACE '{' opt_terms race_arms '}'
    ;

race_arms
    : race_arm
    | race_arms race_arm
    ;

race_arm
    : expr_no_brace ARROW IDENT '.' IDENT arm_sep
    ;

array_lit
    : '[' opt_terms ']'
    | '[' opt_terms array_elems opt_trailing_comma ']'
    ;

array_elems
    : expr
    | array_elems ',' opt_terms expr
    ;

struct_lit
    : '{' opt_terms '}'
    | '{' opt_terms struct_lit_fields opt_trailing_comma '}'
    ;

struct_lit_fields
    : struct_lit_field
    | struct_lit_fields ',' opt_terms struct_lit_field
    ;

struct_lit_field
    : IDENT ':' expr
    ;

opt_trailing_comma
    : /* empty */
    | ',' opt_terms
    ;

%%
