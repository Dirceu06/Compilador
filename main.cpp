/**
 * entrega parcial ap2 - analisador sintatico
 *
 * dirceu morais da costa junior (2669455)
 * lucas henrique motta (2669730)
 */

#include <iostream>
#include "Semantico.h"
#include "Sintatico.h"

/**
 * analisa o arquivo indicado na linha de comando
 * retorna 0 para fonte valido, 1 para erro de analise e 2 para erro de uso ou abertura
 */
int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Uso: " << argv[0] << " <arquivo.gyh>\n";
        return 2;
    }

    Lexico lexico(argv[1]);
    if (!lexico.arquivoAberto()) {
        return 2;
    }

    // o analisador sintatico pede os tokens conforme avança pelo programa
    Sintatico sintatico(lexico);
    if (!sintatico.analisar()) {
        return 1;
    }

    std::cout << "Programa sintaticamente válido.\n";
    Semantico semantico;
    return semantico.analisarArquivo(argv[1], std::cout);
}
