#ifndef SEMANTICO_H
#define SEMANTICO_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include "Token.h"

class Semantico {
public:
    enum class Tipo { Desconhecido, Inteiro, Real };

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

    bool valido() const { return erros.empty(); }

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
