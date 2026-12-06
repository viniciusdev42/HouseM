#ifndef PAGE_MANAGER_HPP
#define PAGE_MANAGER_HPP

#include <cstdint>
#include <vector>

#include "../page/page.hpp"
#include "../page_buffer/page_buffer.hpp"

/**
 * Gerenciador de paginas.
 *
 * Responsável por alocar/liberar pageIds e por obter paginas por meio do
 * buffer de paginas, que é quem mantém as paginas na memória e as persiste por meio do gerenciador de disco.
 */
class PageManager {
public:
    explicit PageManager(PageBuffer& pageBuffer) noexcept;

    PageManager(const PageManager&) = delete;
    PageManager& operator=(const PageManager&) = delete;

    /**
     * Aloca uma pagina nova e vazia diretamente no buffer de paginas (já inicializada
     * com seu pageId e marcada como suja). Reaproveita o id de uma pagina
     * previamente liberada, se houver.
     *
     * A pagina retornada permanece fixada; o chamador deve liberá-la com
     * PageBuffer::unpin() quando terminar de utilizá-la.
     *
     * @return Ponteiro para a pagina; nullptr se não for possível alocar
     *         (falta de memória, esgotamento de ids, ou nenhum frame
     *         disponível no buffer).
     */
    Page* allocatePage();

    /** Obtém uma pagina pelo identificador através do buffer de paginas (retorna fixada). */
    Page* getPage(std::uint32_t pageId);

    /**
     * Devolve o pageId à free list. Se a pagina ainda estiver no buffer, ela é
     * descartada sem ser gravada em disco.
     *
     * @return true em caso de sucesso; false se o pageId não existir, a pagina
     *         já estiver liberada ou ainda estiver fixada.
     */
    bool freePage(std::uint32_t pageId);

private:
    PageBuffer& pageBuffer_;

    /** Indexado por pageId. true = id alocado; false = id liberado. */
    std::vector<bool> allocated_;

    /** Pilha de pageIds liberados, disponíveis para reaproveitamento. */
    std::vector<std::uint32_t> freePageIds_;
};

#endif // PAGE_MANAGER_HPP