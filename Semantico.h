#ifndef SEMANTICO_H
#define SEMANTICO_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <memory>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>
#include "Lexico.h"

class Semantico {
public:
    /** Executa a etapa semântica sobre os tokens de um fonte já validado pelo sintático. */
    int analisarArquivo(const std::string& arquivo, std::ostream& saida) {
        Lexico lexico(arquivo);
        if (!lexico.arquivoAberto()) {
            return 2;
        }
        std::vector<Token> tokens;
        while (auto token = std::unique_ptr<Token>(lexico.proximoToken())) {
            if (token->tipo == "ErroLexico") {
                saida << "Erro lexico (linha " << token->linha << ", coluna " << token->coluna
                      << "): " << token->erro << '\n';
                return 1;
            }
            tokens.push_back(std::move(*token));
        }

        if (!analisar(tokens)) {
            imprimirErros(saida);
            return 1;
        }
        saida << "Programa semanticamente válido.\n";
        imprimirResultado(saida);
        return 0;
    }

    /** Aplica ações semânticas às regras a partir de tokens já validados. */
    bool analisar(const std::vector<Token>& tokens) {
        simbolos.clear();
        erros.clear();
        traducao.str("");
        traducao.clear();

        Cursor cursor(tokens);
        try {
            cursor.exigir("Delim");
            cursor.exigir("PCDec");
            emitir(0, ":DEC");
            do {
                const Token& nome = cursor.exigir("Var");
                cursor.exigir("Delim");
                const Token& tipo = cursor.eh("PCInt") ? cursor.ler() : cursor.exigir("PCReal");
                declarar(nome, tipo.tipo == "PCInt" ? Tipo::Inteiro : Tipo::Real);
                emitir(0, nome.lexema + ":" + tipo.lexema);
            } while (cursor.eh("Var"));

            cursor.exigir("Delim");
            cursor.exigir("PCProg");
            emitir(0, ":PROG");
            do {
                comando(cursor, 0);
            } while (cursor.atual());
        } catch (const EntradaInvalida&) {
            const std::string mensagem = "entrada inválida para a etapa semântica";
            if (const Token* token = cursor.atual()) {
                erro(*token, mensagem);
            } else {
                erros.push_back("Erro semântico: " + mensagem + " no fim do arquivo");
            }
        }
        return erros.empty();
    }

private:
    struct EntradaInvalida {};

    class Cursor {
    public:
        explicit Cursor(const std::vector<Token>& tokens) : tokens(tokens) {}

        const Token* atual() const { return posicao < tokens.size() ? &tokens[posicao] : nullptr; }

        bool eh(std::string_view tipo) const {
            return atual() && atual()->tipo == tipo;
        }

        const Token& ler() {
            if (!atual()) {
                throw EntradaInvalida{};
            }
            return tokens[posicao++];
        }

        const Token& exigir(std::string_view tipo) {
            if (!eh(tipo)) {
                throw EntradaInvalida{};
            }
            return ler();
        }

        bool aceitar(std::string_view tipo) {
            if (!eh(tipo)) {
                return false;
            }
            ler();
            return true;
        }

    private:
        const std::vector<Token>& tokens;
        std::size_t posicao = 0;
    };

    enum class Tipo { Desconhecido, Inteiro, Real };
    enum Precedencia { SemOperador, Logica, Relacional, Aditiva, Multiplicativa };

    struct Expressao {
        Tipo tipo;
        std::string traducao;
        std::optional<double> constante = std::nullopt;
    };

    void declarar(const Token& nome, Tipo tipo) {
        const auto [entrada, inserido] = simbolos.emplace(
            nome.lexema, Simbolo{tipo, nome.linha, nome.coluna});
        if (!inserido) {
            erro(nome, "variável '" + nome.lexema + "' já declarada na linha "
                + std::to_string(entrada->second.linha));
        }
    }

    Tipo consultar(const Token& nome) {
        const auto entrada = simbolos.find(nome.lexema);
        if (entrada == simbolos.end()) {
            erro(nome, "variável '" + nome.lexema + "' não declarada");
            return Tipo::Desconhecido;
        }
        return entrada->second.tipo;
    }

    void verificarAtribuicao(const Token& destino, const Expressao& valor) {
        // INT pode ser promovido a REAL. A conversão inversa perderia a parte fracionária.
        if (consultar(destino) == Tipo::Inteiro && valor.tipo == Tipo::Real) {
            erro(destino, "não é possível atribuir REAL a '" + destino.lexema + "' do tipo INT");
        }
    }

    void comando(Cursor& cursor, std::size_t recuo) {
        if (cursor.eh("Var")) {
            const auto& destino = cursor.ler();
            cursor.exigir("Atrib");
            const auto valor = expressao(cursor, Aditiva, Aditiva);
            verificarAtribuicao(destino, valor);
            emitir(recuo, destino.lexema + " := " + valor.traducao);
        } else if (cursor.aceitar("PCLer")) {
            const auto& nome = cursor.exigir("Var");
            consultar(nome);
            emitir(recuo, "LER " + nome.lexema);
        } else if (cursor.aceitar("PCImprimir")) {
            if (cursor.eh("Var")) {
                const auto& argumento = cursor.ler();
                consultar(argumento);
                emitir(recuo, "IMPRIMIR " + argumento.lexema);
            } else {
                const auto& argumento = cursor.exigir("Cadeia");
                emitir(recuo, "IMPRIMIR \"" + argumento.lexema + "\"");
            }
        } else if (cursor.aceitar("PCSe")) {
            const auto teste = expressao(cursor, Logica, Logica);
            cursor.exigir("PCEntao");
            emitir(recuo, "SE " + teste.traducao + " ENTAO");
            comando(cursor, recuo + 1);
            if (cursor.aceitar("PCSenao")) {
                emitir(recuo, "SENAO");
                comando(cursor, recuo + 1);
            }
            emitir(recuo, "FIM SE");
        } else if (cursor.aceitar("PCEnqto")) {
            emitir(recuo, "ENQTO " + expressao(cursor, Logica, Logica).traducao);
            bloco(cursor, recuo);
        } else if (cursor.eh("PCIni")) {
            bloco(cursor, recuo);
        } else {
            throw EntradaInvalida{};
        }
    }

    void bloco(Cursor& cursor, std::size_t recuo) {
        cursor.exigir("PCIni");
        emitir(recuo, "INI");
        do {
            comando(cursor, recuo + 1);
        } while (!cursor.eh("PCFim"));
        cursor.exigir("PCFim");
        emitir(recuo, "FIM");
    }

    static Precedencia precedencia(const Token* token) {
        if (!token) {
            return SemOperador;
        }
        const auto& tipo = token->tipo;
        if (tipo == "OpAritMult" || tipo == "OpAritDiv") {
            return Multiplicativa;
        }
        if (tipo == "OpAritSoma" || tipo == "OpAritSub") {
            return Aditiva;
        }
        if (tipo.compare(0, 5, "OpRel") == 0) {
            return Relacional;
        }
        return tipo == "OpBoolE" || tipo == "OpBoolOu" ? Logica : SemOperador;
    }

    Expressao expressao(Cursor& cursor, int minimo, int nivelDoGrupo) {
        Expressao esquerda = fator(cursor, nivelDoGrupo);
        for (auto nivel = precedencia(cursor.atual()); nivel >= minimo;
             nivel = precedencia(cursor.atual())) {
            const auto& operador = cursor.ler();
            const auto direita = expressao(cursor, nivel + 1, nivelDoGrupo);
            if (nivel >= Aditiva) {
                esquerda = operacao(operador, esquerda, direita);
            } else {
                esquerda = {Tipo::Desconhecido, "(" + esquerda.traducao + " " + operador.lexema
                    + " " + direita.traducao + ")"};
            }
        }
        return esquerda;
    }

    Expressao fator(Cursor& cursor, int nivelDoGrupo) {
        if (cursor.aceitar("AbrePar")) {
            auto grupo = expressao(cursor, nivelDoGrupo, nivelDoGrupo);
            cursor.exigir("FechaPar");
            return grupo;
        }
        if (cursor.eh("Var")) {
            const auto& token = cursor.ler();
            return {consultar(token), token.lexema};
        }
        if (cursor.eh("NumInt") || cursor.eh("NumReal")) {
            return numero(cursor.ler());
        }
        throw EntradaInvalida{};
    }

    Expressao numero(const Token& token) const {
        const Tipo tipo = token.tipo == "NumInt" ? Tipo::Inteiro : Tipo::Real;
        Expressao resultado{tipo, token.lexema};
        std::istringstream entrada(token.lexema);
        entrada.imbue(std::locale::classic());
        double valor;
        if (entrada >> valor && std::isfinite(valor) && cabeNaConstante(tipo, valor)) {
            resultado.constante = valor;
        }
        return resultado;
    }

    Expressao operacao(const Token& operador, const Expressao& esquerda,
                       const Expressao& direita) {
        const auto& sinal = operador.lexema;
        const Tipo tipo = tipoNumerico(esquerda.tipo, direita.tipo);
        Expressao resultado{tipo, "(" + esquerda.traducao + " " + sinal + " "
            + direita.traducao + ")"};
        if (sinal == "/" && direita.constante == 0.0) {
            erro(operador, "divisão por zero");
            resultado.tipo = Tipo::Desconhecido;
            return resultado;
        }
        if (!esquerda.constante || !direita.constante) {
            return resultado;
        }

        const double a = *esquerda.constante;
        const double b = *direita.constante;
        double valor;
        if (sinal == "+") {
            valor = a + b;
        } else if (sinal == "-") {
            valor = a - b;
        } else if (sinal == "*") {
            valor = a * b;
        } else {
            valor = tipo == Tipo::Inteiro ? std::trunc(a / b) : a / b;
        }
        if (std::isfinite(valor) && cabeNaConstante(tipo, valor)) {
            resultado.constante = valor;
            resultado.traducao = formatarConstante(tipo, valor);
        }
        return resultado;
    }

    void emitir(std::size_t recuo, const std::string& linha) {
        traducao << std::string(recuo * 2, ' ') << linha << '\n';
    }

public:
    void imprimirErros(std::ostream& saida) const {
        for (const auto& mensagem : erros) {
            saida << mensagem << '\n';
        }
    }

    void imprimirResultado(std::ostream& saida) const {
        std::vector<std::string> nomes;
        nomes.reserve(simbolos.size());
        for (const auto& entrada : simbolos) {
            nomes.push_back(entrada.first);
        }
        std::sort(nomes.begin(), nomes.end());

        saida << "\nTabela de símbolos\n"
              << "Nome\tTipo\tLinha\tColuna\n";
        for (const auto& nome : nomes) {
            const auto& simbolo = simbolos.at(nome);
            saida << nome << '\t' << (simbolo.tipo == Tipo::Inteiro ? "INT" : "REAL")
                  << '\t' << simbolo.linha << '\t' << simbolo.coluna << '\n';
        }
        saida << "\nTradução dirigida pela sintaxe (pseudocódigo)\n" << traducao.str();
    }

private:
    struct Simbolo {
        Tipo tipo;
        int linha;
        int coluna;
    };

    std::unordered_map<std::string, Simbolo> simbolos;
    std::vector<std::string> erros;
    std::ostringstream traducao;

    void erro(const Token& token, const std::string& mensagem) {
        erros.push_back("Erro semântico (linha " + std::to_string(token.linha)
            + ", coluna " + std::to_string(token.coluna) + "): " + mensagem);
    }

    static Tipo tipoNumerico(Tipo esquerda, Tipo direita) {
        if (esquerda == Tipo::Desconhecido || direita == Tipo::Desconhecido) {
            return Tipo::Desconhecido;
        }
        return esquerda == Tipo::Real || direita == Tipo::Real ? Tipo::Real : Tipo::Inteiro;
    }

    static bool cabeNaConstante(Tipo tipo, double valor) {
        // Limita apenas a otimização de inteiros a 32 bits, uma faixa exata em double.
        return tipo != Tipo::Inteiro || (valor >= std::numeric_limits<std::int32_t>::min()
            && valor <= std::numeric_limits<std::int32_t>::max());
    }

    static std::string formatarConstante(Tipo tipo, double valor) {
        if (tipo == Tipo::Inteiro) {
            return std::to_string(static_cast<std::int32_t>(valor));
        }
        std::ostringstream saida;
        saida.imbue(std::locale::classic());
        saida << std::setprecision(std::numeric_limits<double>::max_digits10) << valor;
        std::string texto = saida.str();
        if (texto.find_first_of(".eE") == std::string::npos) {
            texto += ".0";
        }
        return texto;
    }
};

#endif
