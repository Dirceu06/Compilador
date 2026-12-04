#ifndef LEITOR_ARQUIVO_H
#define LEITOR_ARQUIVO_H

#include <fstream>
#include <string>
#include <iostream>

using namespace std;

/** fornece os caracteres do arquivo e acompanha a posição da leitura */
class LeitorArquivo {
private:
    ifstream file;
    int linha = 1;
    int coluna = 1;
    // guarda a posição anterior para devolver o caractere e a posição juntos
    int linhaAnterior = 1;
    int colunaAnterior = 1;

public:
    /** tenta abrir o arquivo e informa pelo terminal se a abertura falhar */
    LeitorArquivo(string arquivo) {
        file.open(arquivo);
        if (!file.is_open()) {
            cerr << "Erro: arquivo nao encontrado -> " << arquivo << endl;
        }
    }

    /** indica se o arquivo esta aberto */
    bool aberto() const { return file.is_open(); }

    /** retorna a linha do proximo caractere, contando a partir de 1 */
    int numeroLinha() const { return linha; }

    /** retorna a coluna do proximo caractere, contando a partir de 1 */
    int numeroColuna() const { return coluna; }

    /** lê um caractere, avança a posição e devolve -1 no fim da leitura */
    int lerProxCaracter() {
        const int caractere = file.get();
        linhaAnterior = linha;
        colunaAnterior = coluna;
        // a quebra de linha faz a contagem de colunas voltar para 1
        if (caractere == '\n') {
            ++linha;
            coluna = 1;
        } else if (caractere != -1) {
            ++coluna;
        }
        return caractere;
    }

    /** consulta o proximo caractere sem avançar a leitura */
    int espiarProxCaracter() { return file.peek(); }

    /** devolve o ultimo caractere lido e restaura a posição correspondente */
    void devolverCaracter() {
        // restaura a posição apenas quando o leitor consegue devolver o caractere
        if (file.unget()) {
            linha = linhaAnterior;
            coluna = colunaAnterior;
        }
    }
};
#endif
