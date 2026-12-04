#ifndef SINTATICO_H
#define SINTATICO_H

#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include "Lexico.h"

/** analisa a estrutura do programa por descida recursiva, com um token por vez */
class Sintatico {
public:
    /** recebe o analisador lexico que fornece os tokens do arquivo */
    explicit Sintatico(Lexico& lexico) : lexico(lexico) {}

    /**
     * exibe a tabela de tokens e inicia o reconhecimento pela regra do programa
     * retorna true se toda a entrada foi reconhecida sem erros
     */
    bool analisar() {
        std::cout << std::left << std::setw(larguraLinha) << "Linha"
                  << std::setw(larguraColuna) << "Coluna"
                  << std::setw(larguraTipo) << "Tipo" << "Lexema\n";
        avancar();
        try {
            programa();
        } catch (const FalhaSintatica&) {
            // se a regra do programa falhar, continua lendo os tokens restantes
            // assim, os erros lexicos posteriores ainda aparecem na tabela
            while (atual) {
                avancar();
            }
        }
        return valido;
    }

private:
    int larguraLinha = 8;
    int larguraColuna = 9;
    int larguraTipo = 20;

    // sinaliza que a regra atual falhou e que o chamador deve retomar a leitura
    struct FalhaSintatica {};
    // forma exigida pela gramatica para cada operando
    enum class Forma { Aritmetica, Condicao };
    // niveis de precedência em ordem crescente, com conjunção e disjunção no mesmo nivel
    enum Precedencia { SemOperador, Logica, Relacional, Aditiva, Multiplicativa };

    Lexico& lexico;
    // token que orienta a proxima decisão do analisador, nulo no fim do arquivo
    std::unique_ptr<Token> atual;
    bool valido = true;

    /** verifica se o token atual tem o tipo pedido sem avançar a leitura */
    bool eh(const char* tipo) const {
        return atual && atual->tipo == tipo;
    }

    /** troca o token atual pelo proximo e exibe a linha da tabela ou o erro lexico */
    void avancar() {
        atual.reset(lexico.proximoToken());
        if (eh("ErroLexico")) {
            diagnosticar("Erro lexico", atual->erro);
        } else if (atual) {
            std::cout << std::setw(larguraLinha) << atual->linha
                      << std::setw(larguraColuna) << atual->coluna
                      << std::setw(larguraTipo) << atual->tipo
                      << std::quoted(atual->lexema) << '\n';
        }
    }

    /** consome o token se o tipo corresponder e o mantem disponivel caso contrario */
    bool aceitar(const char* tipo) {
        if (!eh(tipo)) {
            return false;
        }
        avancar();
        return true;
    }

    /** exige um token obrigatorio e interrompe a regra se encontrar outro tipo */
    void exigir(const char* tipo, const std::string& descricao) {
        if (!aceitar(tipo)) {
            falhar(descricao);
        }
    }

    /** mostra a mensagem de erro na posição atual e marca a entrada como invalida */
    void diagnosticar(const char* categoria, const std::string& mensagem) {
        valido = false;
        // no fim do arquivo, a posição vem do leitor porque o token atual fica nulo
        const int linha = atual ? atual->linha : lexico.numeroLinha();
        const int coluna = atual ? atual->coluna : lexico.numeroColuna();
        // usa a mesma saida da tabela para manter a ordem entre tokens e erros
        std::cout << categoria << " (linha " << linha << ", coluna " << coluna
                  << "): " << mensagem << std::endl;
    }

    /** informa o que a regra esperava e o que foi encontrado na entrada */
    void diagnosticarEsperado(const std::string& esperado) {
        const std::string encontrado = atual
            ? atual->tipo + " ('" + atual->lexema + "')"
            : "fim de arquivo";
        diagnosticar("Erro sintatico", "esperado " + esperado + " antes de " + encontrado);
    }

    /** abandona a regra atual apos tratar o erro e devolve o controle ao chamador */
    [[noreturn]] void falhar(const std::string& esperado) {
        if (eh("ErroLexico")) {
            // a mensagem do erro lexico apareceu na tabela ao ler este token
            avancar();
        } else {
            diagnosticarEsperado(esperado);
        }
        throw FalhaSintatica{};
    }

    /** reconhece a seção de declarações, a de comandos e o fim do arquivo */
    void programa() {
        exigir("Delim", "delimitador ':'");
        exigir("PCDec", "'DEC'");
        listaDeclaracoes();
        exigir("Delim", "delimitador ':'");
        exigir("PCProg", "'PROG'");
        listaComandos(false);
    }

    /** identifica o fim do arquivo ou um possivel começo da seção de comandos */
    bool fimDasDeclaracoes() const {
        return !atual || eh("Delim") || eh("PCProg");
    }

    /** reconhece pelo menos uma declaração e retoma a leitura se uma delas falhar */
    void listaDeclaracoes() {
        if (fimDasDeclaracoes()) {
            diagnosticarEsperado("ao menos uma declaração");
        }
        while (!fimDasDeclaracoes()) {
            try {
                declaracao();
            } catch (const FalhaSintatica&) {
                // para antes da proxima declaração ou da proxima seção para retomar dali
                while (!fimDasDeclaracoes() && !eh("Var")) {
                    avancar();
                }
            }
        }
    }

    /** reconhece o nome da variavel, os dois-pontos e o tipo inteiro ou real */
    void declaracao() {
        exigir("Var", "variável");
        if (eh("PCInt") || eh("PCReal")) {
            // se o tipo vier logo apos o nome, aponta o ':' ausente e aproveita o tipo
            diagnosticarEsperado("delimitador ':'");
        } else {
            exigir("Delim", "delimitador ':'");
        }
        if (!aceitar("PCInt") && !aceitar("PCReal")) {
            falhar("'INT' ou 'REAL'");
        }
    }

    /** verifica se o token atual pode ser o primeiro de um comando */
    bool inicioDeComando() const {
        return eh("Var") || eh("PCLer") || eh("PCImprimir") || eh("PCSe")
            || eh("PCEnqto") || eh("PCIni");
    }

    /** identifica onde termina uma lista de comandos, no programa ou dentro de um bloco */
    bool fimDaListaDeComandos(bool dentroDeBloco) const {
        // o começo do ramo alternativo tambem para a lista interna
        // assim, o reconhecimento do bloco aponta o fechamento ausente nessa posição
        return !atual || (dentroDeBloco && (eh("PCFim") || eh("PCSenao")));
    }

    /** reconhece pelo menos um comando e retoma a leitura se algum deles falhar */
    void listaComandos(bool dentroDeBloco) {
        if (fimDaListaDeComandos(dentroDeBloco)) {
            diagnosticarEsperado("ao menos um comando");
        }
        while (!fimDaListaDeComandos(dentroDeBloco)) {
            try {
                comando();
            } catch (const FalhaSintatica&) {
                // pula o trecho com erro e preserva o primeiro token do proximo comando
                // o fechamento do bloco tambem fica para o chamador
                while (!fimDaListaDeComandos(dentroDeBloco) && !inicioDeComando()) {
                    avancar();
                }
            }
        }
    }

    /** identifica o token de erro gerado por um '=' isolado */
    bool igualIsolado() const {
        return eh("ErroLexico") && atual->lexema == "=";
    }

    /** escolhe o tipo de comando pelo primeiro token e reconhece o restante da regra */
    void comando() {
        if (aceitar("Var")) {
            if (igualIsolado()) {
                // segue para a expressão como se tivesse encontrado ':=' e mantem o erro registrado
                avancar();
            } else {
                exigir("Atrib", "atribuição ':='");
            }
            // na atribuição, o mesmo limite aritmetico vale dentro dos parênteses
            expressao(Aditiva, Aditiva);
        } else if (aceitar("PCLer")) {
            exigir("Var", "variável depois de 'LER'");
        } else if (aceitar("PCImprimir")) {
            if (!aceitar("Var") && !aceitar("Cadeia")) {
                falhar("variável ou cadeia de caracteres depois de 'IMPRIMIR'");
            }
        } else if (aceitar("PCSe")) {
            condicao();
            exigir("PCEntao", "'ENTAO'");
            // reconhecer o corpo primeiro liga o ramo alternativo ao condicional mais interno
            comando();
            if (aceitar("PCSenao")) {
                comando();
            }
        } else if (aceitar("PCEnqto")) {
            condicao();
            // a repetição exige um bloco completo logo depois da condição
            bloco();
        } else if (eh("PCIni")) {
            // deixa o token de abertura para a regra que reconhece o bloco
            bloco();
        } else {
            falhar("comando");
        }
    }

    /** reconhece a abertura do bloco, a lista de comandos e o fechamento obrigatorio */
    void bloco() {
        exigir("PCIni", "'INI'");
        listaComandos(true);
        exigir("PCFim", "'FIM'");
    }

    /** reconhece uma comparação ou uma combinação de condições */
    void condicao() {
        if (expressao(Logica, Logica) != Forma::Condicao) {
            falhar("operador relacional");
        }
    }

    /** devolve a precedência do operador atual ou indica a ausência de operador */
    Precedencia precedencia(int nivelDoGrupo) const {
        if (eh("OpAritMult") || eh("OpAritDiv")) {
            return Multiplicativa;
        }
        if (eh("OpAritSoma") || eh("OpAritSub")) {
            return Aditiva;
        }
        // em uma condição, trata o '=' isolado como '==' para continuar depois do erro
        if ((atual && atual->tipo.compare(0, 5, "OpRel") == 0)
            || (nivelDoGrupo == Logica && igualIsolado())) {
            return Relacional;
        }
        if (eh("OpBoolE") || eh("OpBoolOu")) {
            return Logica;
        }
        return SemOperador;
    }

    /**
     * agrupa os operadores por precedência e devolve a forma da expressão
     * o primeiro limite controla o que esta chamada pode consumir
     * o segundo indica em que nivel recomeçar dentro dos parênteses
     */
    Forma expressao(int minimo, int nivelDoGrupo) {
        Forma esquerda = fator(nivelDoGrupo);
        for (Precedencia nivel = precedencia(nivelDoGrupo); nivel >= minimo;
             nivel = precedencia(nivelDoGrupo)) {
            // operadores logicos ligam condições
            // comparações e operações aritmeticas usam operandos aritmeticos
            const Forma operando = nivel == Logica ? Forma::Condicao : Forma::Aritmetica;
            exigirForma(esquerda, operando);
            avancar();

            // primeiro agrupa os operadores mais fortes à direita, como em 2 + (3 * 4)
            // os do mesmo nivel ficam para a proxima volta e são agrupados da esquerda para a direita
            const Forma direita = expressao(nivel + 1, nivelDoGrupo);
            exigirForma(direita, operando);
            // o resultado de uma comparação pode entrar numa operação logica
            // em x < y < z, a segunda comparação falha porque o lado esquerdo ficou sendo uma condição
            esquerda = nivel <= Relacional ? Forma::Condicao : Forma::Aritmetica;
        }
        return esquerda;
    }

    /** exige a forma de operando esperada pela regra e aponta uma falha se ela diferir */
    void exigirForma(Forma encontrada, Forma esperada) {
        if (encontrada != esperada) {
            falhar(esperada == Forma::Condicao ? "condição relacional" : "expressão aritmética");
        }
    }

    /** reconhece uma variavel, um numero ou um grupo entre parênteses */
    Forma fator(int nivelDoGrupo) {
        if (aceitar("Var") || aceitar("NumInt") || aceitar("NumReal")) {
            return Forma::Aritmetica;
        }
        if (aceitar("AbrePar")) {
            // dentro dos parênteses, volta ao limite do contexto em que a expressão começou
            const Forma forma = expressao(nivelDoGrupo, nivelDoGrupo);
            exigir("FechaPar", "')'");
            return forma;
        }
        falhar("variável, número ou expressão entre parênteses");
    }
};

#endif
