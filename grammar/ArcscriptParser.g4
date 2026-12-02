parser grammar ArcscriptParser;

// Insert here @header for C++ parser.

options {
	tokenVocab = ArcscriptLexer;
	superClass = ArcscriptParserBase;
}

input: condition EOF | script EOF;

condition: codestart expression codeend;

script: script_section+;

script_section:
	blockquote+?
	| paragraph+?
	| assignment_segment
	| function_call_segment
	| empty_code_segment
	| conditional_section;

blockquote:
	BLOCKQUOTESTART (
		paragraph
		| assignment_segment
		| function_call_segment
		| empty_code_segment
	)* BLOCKQUOTEEND;

paragraph: paragraph_start PARAGRAPHEND { this.currentLine++;};

paragraph_start:
	PARAGRAPHSTART { this.setLineStart($PARAGRAPHSTART); }
	| BQ_PARAGRAPHSTART { this.setLineStart($BQ_PARAGRAPHSTART); };

codestart:
	CODESTART { this.currentLine++; this.setLineStart($CODESTART);}
	| BQ_CODESTART { this.currentLine++; this.setLineStart($BQ_CODESTART);};

codeend: CODEEND;

assignment_segment: codestart statement_assignment codeend;

function_call_segment: codestart function_call codeend;

// An empty code block, e.g. one the editor has just inserted. It is valid and
// does nothing. Whitespace inside the block is skipped by the lexer.
empty_code_segment: codestart codeend;

conditional_section:
	if_section else_if_section* else_section? endif_segment;

if_section: codestart if_clause codeend script;

else_if_section: codestart else_if_clause codeend script;

else_section: codestart ELSEKEYWORD codeend script;

if_clause: IFKEYWORD expression;

else_if_clause: ELSEIFKEYWORD expression;

endif_segment: codestart ENDIFKEYWORD codeend;

statement_assignment:
	assignable (
		ASSIGNADD
		| ASSIGNSUB
		| ASSIGNMUL
		| ASSIGNDIV
		| ASSIGNMOD
		| ASSIGN
	) expression {this.validateEnums($ctx);};

assignable: identifier {this.assertAssignable($identifier.ctx);};

identifier_list:
	identifier {this.assertVariable($identifier.ctx);} (
		',' identifier {this.assertVariable($identifier.ctx);}
	)*;

argument_list: argument (',' argument)*;

argument: expression | mention;

mention:
	MENTION_TAG_OPEN attr += mention_attributes* '>' MENTION_LABEL? TAG_OPEN MENTION_TAG_CLOSE {this.assertMention($attr)
		}?;

mention_attributes: ATTR_NAME (TAG_EQUALS ATTR_VALUE)?;

expression:
	(NEG | NOTKEYWORD) expression											# UnaryExpression
	| ADD expression														# UnaryExpression
	| SUB expression														# UnaryExpression
	| expression (MUL | DIV | MOD) expression								# MultiplicativeExpression
	| expression (ADD | SUB) expression										# AdditiveExpression
	| expression (LT | GT | LE | GE) expression {this.validateEnums($ctx);}	# ComparisonExpression
	| expression (EQ | NE | (ISKEYWORD NOTKEYWORD) | ISKEYWORD) expression {this.validateEnums($ctx);}	# ComparisonExpression
	| expression (AND | ANDKEYWORD) expression								# ComparisonExpression
	| expression (OR | ORKEYWORD) expression								# ComparisonExpression
	| identifier {this.assertVariable($identifier.ctx);}					# IdentifierExpression
	| '(' expression ')'													# ParenthesizedExpression
	| function_call															# FunctionCallExpression
	| literal																# LiteralExpression;

literal: BOOLEAN | STRING | numeric_literal;

numeric_literal: FLOAT | INTEGER;

identifier: IDENTIFIER | IDENTIFIER '.' IDENTIFIER;

function_call:
	FNAME LPAREN identifier_list? RPAREN {this.assertFunctionArguments($FNAME, $identifier_list.ctx);
		}
	| FNAME LPAREN argument_list? RPAREN {this.assertFunctionArguments($FNAME, $argument_list.ctx);}
		;
