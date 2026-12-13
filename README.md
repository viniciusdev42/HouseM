# HouseM

## Visão Geral

### Descrição

O HouseM é um gerenciador de tarefas domésticas desenvolvido em C++ que serve como aplicação e laboratório de estruturas de dados. Nele, cada estrutura de dados existe para resolver uma necessidade concreta do sistema. Cada estrutura possui a sua própria implementação e testes unitários.

Por fora, o HouseM é um gerenciador de tarefas: o usuário cria tarefas com título, descrição, prioridade, prazo e estado (pendente, em andamento, concluída). Por dentro, o HouseM é um projeto de engenharia de software e de algoritmos: as estruturas de dados do conteúdo programático (indexação, busca, agendamento, dependências e processamento de texto) são implementadas do zero, sem delegar às estruturas da biblioteca padrão. O restante do sistema (repositório em memória, serviços e entidades) usa a biblioteca padrão do C++ (`std::unordered_map`, `std::set`, `std::vector` etc.).

O sistema **não utiliza banco de dados**. Os dados da tarefa ficam em memória durante a execução do programa (veja a seção *Persistência*).

O HouseM utiliza as seguintes estruturas de dados:

1. `Hash Table`: Permite o **acesso direto** à tarefa pelo ID
2. `Fila de Prioridade (Heap)`: Permite sugerir a **próxima tarefa** a ser executada (prioridade e, em seguida, prazo)
3. `Árvore AVL`: Permite **índices ordenados** (título, prazo, prioridade)
4. `Árvore B`: Permite a **consulta por faixa de prazo** (hoje, próximos 7 dias)
5. `Árvore TRIE`: Permite a busca por **prefixo** e **autocomplete**
6. `Processamento de Cadeia de Caracteres`: Permite a **normalização, a tokenização e a busca textual** (KMP e Boyer-Moore) e o **"você quis dizer"** (Levenshtein). O Rabin-Karp também está implementado e testado, mas a interface não o usa. O projeto também traz um Suffix Array (prefix doubling + LCP), implementado e testado, mas ainda não usado pela interface
7. `Grafos`: Permite gerenciar a **dependência entre tarefas**, a **detecção de ciclos** e a **ordenação topológica**
8. `Busca Digital`: Permite a busca baseada em **dígitos** (Digital Search Tree), usada no teste rápido de **título repetido**

### Funcionalidades

- **CRUD de tarefas**: criar, ler (lista com busca, ordenação e filtro), atualizar (editar, iniciar, concluir) e excluir
- **Busca textual** sem diferença de acentos e maiúsculas, com **autocomplete** e sugestão **"você quis dizer"**
- **Ordenação** por prioridade, prazo, nome ou ordem de execução
- **Filtro por prazo**: hoje e próximos 7 dias
- **Próxima tarefa sugerida**, por prioridade e prazo, ignorando tarefas concluídas ou bloqueadas
- **Dependências** entre tarefas, com recusa de ciclos e indicação das tarefas bloqueadas
- **Aviso de título repetido** ao criar ou editar uma tarefa
- **Sugestão de títulos frequentes** ao criar uma tarefa (os cinco títulos mais usados)

### Onde cada estrutura é usada

| Item do conteúdo programático | Estrutura | Funcionalidade |
| --- | --- | --- |
| Tabelas de dispersão | `HashTable` | Acesso à tarefa pelo id |
| Listas de prioridades | `PriorityList` (heap) | Próxima tarefa sugerida |
| Árvores balanceadas | `AVLTree`, `BTree` | Ordenações (AVL) e filtro de prazo (Árvore B) |
| Busca digital | `DigitalSearchTree` | Teste de título repetido |
| Grafos | `Graph` | Dependências, ciclos e ordem de execução |
| Cadeias de caracteres | KMP, Boyer-Moore, Levenshtein, `Trie` | Busca, autocomplete e "você quis dizer" |

Os índices são montados pelo `TaskIndexService`, e as dependências ficam no `DependencyService`.

### Arquitetura

O HouseM utiliza o padrão arquitetural **MVC (Model-View-Controller)**. Ele separa a representação dos dados e as regras da aplicação, a interface apresentada ao usuário e o tratamento das interações. Essa divisão busca reduzir o acoplamento, facilitar os testes e permitir que cada parte evolua sem exigir alterações desnecessárias nas demais.

O HouseM segue os seguintes princípios:

1. **Separação de Responsabilidades**: cada componente possui um propósito claro

2. **Baixo Acoplamento**: alterações na GUI não devem exigir mudanças nas estruturas de dados

3. **Alta Coesão**: funcionalidades relacionadas ficam agrupadas em componentes especializados

4. **Encapsulamento:** detalhes internos de algoritmos e armazenamento não são expostos à interface

5. **Independência da GUI:** o núcleo pode ser compilado e testado sem iniciar a interface

6. **Testabilidade:** as camadas e estruturas devem poder ser testadas isoladamente

7. **Evolução Incremental:** novas funcionalidades devem ser integradas sem concentração de responsabilidades

#### Model

O Model representa os dados do domínio, aplica as regras de negócio e coordena o acesso aos dados necessários ao funcionamento do sistema. As suas responsabilidades são:

1. Representar as entidades do domínio, como `Task` e `Dependency`

2. Aplicar e validar regras de negócio relacionadas às tarefas e às suas dependências

3. Coordenar o acesso aos registros e aos índices utilizados pela aplicação

4. Integrar as estruturas de dados às funcionalidades que necessitam delas

5. Expor operações e resultados sem depender de elementos da interface gráfica

Task e Dependency são as entidades do domínio, representando os principais conceitos do sistema.

Task representa uma tarefa, possuindo identificador, título, descrição, prioridade, prazo e estado.

Dependency representa uma relação de dependência entre tarefas.

O Model é dividido em:

- **Entities**: `Task`, `Dependency` (e `Project`, ainda não utilizada pela interface)
- **Repository**: `ITaskRepository` e `InMemoryTaskRepository` (armazenamento em memória com índices secundários)
- **Services**: `TaskService` (criar, ler, atualizar e excluir tarefas), `DependencyService` (grafo de dependências), `TaskIndexService` (índices usados pela interface), `SearchService` e `SchedulerService`
- **Structures**: as estruturas de dados listadas acima
- **Storage**: camada de armazenamento em páginas (veja *Persistência*)

#### View

A View é responsável pela apresentação das informações e pela captura visual das interações do usuário. As suas responsabilidades são:

1. Exibir tarefas, prioridades, prazos e estados

2. Apresentar formulários de criação e edição

3. Exibir resultados de pesquisa e mensagens compreensíveis

4. Indicar tarefas bloqueadas por dependências

5. Encaminhar as ações do usuário aos Controllers correspondentes

6. Atualizar a apresentação a partir dos resultados fornecidos pela aplicação

A View não executa algoritmos de estruturas de dados, não manipula diretamente os arquivos de persistência e não implementa regras de negócio.

#### Controller

O Controller recebe as ações originadas na View e coordena a execução das operações correspondentes no Model. As suas responsabilidades são:

1. Receber comandos da interface, como criar, editar, concluir ou remover uma tarefa

2. Verificar a validade dos dados de entrada no contexto da operação

3. Invocar as operações apropriadas dos serviços do Model (`TaskService`, `DependencyService` e `TaskIndexService`)

4. Tratar resultados e erros da operação

5. Fornecer à View os dados necessários para atualizar a apresentação

O Controller não implementa as operações internas da AVL, TRIE, Hash Table ou qualquer outra estrutura. O seu papel é coordenar o fluxo da interação, não substituir os componentes especializados.

### Persistência

O HouseM não utiliza banco de dados. Atualmente, as tarefas são mantidas em memória (`InMemoryTaskRepository`) e **são perdidas ao fechar o programa**.

O projeto inclui uma camada de armazenamento em páginas implementada do zero (`DiskManager`, `PageManager`, `PageBuffer`, `Page` e `Serializer`), com testes unitários, e uma Árvore B que pode ser usada como índice. Essa camada ainda **não está integrada** à aplicação: hoje a Árvore B é usada apenas como índice em memória (consulta por faixa de prazo). A integração com o repositório é uma evolução prevista.

### Framework

O framework gráfico escolhido foi o **Qt6/Qt Widgets** devido à escolha de arquitetura e linguagem. O Qt permite desenvolver a interface gráfica sem a necessidade de introduzir outra linguagem principal no projeto. Além disso, os slots do Qt facilitam a comunicação entre a interface e o Controller, sem exigir que as estruturas de dados dependam da GUI. Por fim, o Qt é fácil de ser integrado com o **CMake**, o que facilita a organização e compilação modular do projeto.

### Compilação

Requisitos: compilador com C++17, CMake 3.21 ou superior e Qt 6 (Widgets).

```bash
cmake -S . -B build
cmake --build build
```

Se o Qt não for encontrado, informe o caminho com `-DCMAKE_PREFIX_PATH=<caminho do Qt>`. Para compilar apenas o núcleo (sem Qt):

```bash
cmake -S . -B build -DHOUSEM_BUILD_GUI=OFF
cmake --build build
```

### Testes

Cada arquivo `src/test/**/*_test.cpp` vira um executável de teste, registrado no CTest. Para compilar o núcleo e rodar todos os testes (sem Qt):

```bash
cmake -S . -B build -DHOUSEM_BUILD_GUI=OFF
cmake --build build
ctest --test-dir build
```

São 30 executáveis, cobrindo entidades, repositório, serviços, estruturas, cadeias de caracteres e armazenamento. A interface gráfica não possui testes automatizados, e o Boyer-Moore ainda não tem teste dedicado.

### Limitações

- As tarefas **não são salvas**: são perdidas ao fechar o programa.
- A camada de armazenamento em páginas não está integrada ao repositório.
- O Suffix Array, o Rabin-Karp e a entidade `Project` existem, mas nenhuma tela os utiliza.

### Estrutura

``` Text
HouseM/
├── CMakeLists.txt
├── src/
│   ├── main/
│   │   ├── main.cpp
│   │   ├── model/
│   │   │   ├── entities/        (task, dependency, project)
│   │   │   ├── repository/      (task_repository)
│   │   │   ├── services/        (task, dependency, search, scheduler, task_index)
│   │   │   ├── storage/         (disk_manager, page, page_buffer, page_manager, serializer)
│   │   │   └── structures/
│   │   │       ├── avl/
│   │   │       ├── b_tree/
│   │   │       ├── digital_search/
│   │   │       ├── graph/
│   │   │       ├── hash_table/
│   │   │       ├── priority_list/
│   │   │       ├── trie/
│   │   │       └── string/      (algorithms, core, indexing, normalization, tokenization)
│   │   ├── view/
│   │   │   ├── common/
│   │   │   ├── dialogs/
│   │   │   ├── task_page/
│   │   │   ├── theme/
│   │   │   └── windows/
│   │   └── controller/
│   └── test/
│       └── model/               (entities, repository, services, storage, string, structures)
```
