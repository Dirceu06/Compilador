#ifndef TOKEN_H
#define TOKEN_H

#include <string>
#include <iostream>

using namespace std;

/** guarda o texto reconhecido, seu tipo e a posição onde começa */
class Token {
public:
    string lexema;
    string tipo;
    string erro; // mensagem associada a um token de erro lexico
    int id = 0;
    int linha;
    int coluna;

    /** cria o token com o texto, o tipo e a posição inicial */
    Token(string lexema, string tipo, int linha = 1, int coluna = 1)
        : lexema(lexema), tipo(tipo), linha(linha), coluna(coluna) {}

    /** devolve o texto associado ao token */
    string getLexema() { return lexema; }

    /** troca o texto associado ao token */
    void setLexema(string l) { lexema = l; }

    /** devolve o tipo do token */
    string getTipo() { return tipo; }

    /** troca o tipo do token */
    void setTipo(string t) { tipo = t; }

    /** devolve o identificador numerico armazenado */
    int getId() { return id; }

    /** copia o identificador numerico a partir do endereço recebido */
    void setId(int *i) { id = *i; }

    /** formata o token como <tipo, lexema> */
    string toString() {
        return "<" + tipo + ", " + lexema + ">";
    }
};

#endif
