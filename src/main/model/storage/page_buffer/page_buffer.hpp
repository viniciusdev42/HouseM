#ifndef PAGE_BUFFER_HPP
#define PAGE_BUFFER_HPP

#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>
#include <vector>

#include "../page/page.hpp"
#include "../disk_manager/disk_manager.hpp"

/**
 * Buffer pool de Pages em memória, com política de substituição LRU.
 *
 * Uma pagina fixada (pinCount > 0) está em uso e nunca é substituída.
 * Quando o pinCount chega a zero, a pagina torna-se candidata à substituição.
 * Páginas sujas são gravadas no disco antes de serem substituídas.
 *
 * Esta classe não é thread-safe.
 */
class PageBuffer {
public:
    /**
     * @param capacity Número de frames (Pages) mantidos em memória (> 0).
     * @param diskManager Gerenciador de leitura/gravação em disco. Deve
     *                    sobreviver ao PageBuffer.
     * @throws std::invalid_argument se capacity == 0.
     */
    PageBuffer(std::size_t capacity, DiskManager& diskManager);

    PageBuffer(const PageBuffer&) = delete;
    PageBuffer& operator=(const PageBuffer&) = delete;

    /**
     * Obtém a pagina e a pina (incrementa o pinCount).
     * Se a pagina não estiver no buffer, ela é lida do disco,
     * substituindo (via LRU) uma pagina não fixada se necessário.
     *
     * @return Ponteiro para a pagina, válido enquanto ela permanecer fixada;
     *         nullptr se todos os frames estiverem pinados, se a leitura
     *         falhar ou se a gravação de uma pagina suja a ser substituída falhar.
     */
    Page* fetch(std::uint32_t pageId);

    /**
     * Incrementa o pinCount de uma pagina que já está no buffer.
     * @return true em caso de sucesso; false se a pagina não estiver no buffer.
     */
    bool pin(std::uint32_t pageId);

    /**
     * Decrementa o pinCount da pagina.
     * @param isDirty true se o chamador modificou a pagina; marca o frame como sujo
     *                (a marca nunca é removida por um unpin com false).
     * @return true em caso de sucesso; false se a pagina não estiver no buffer
     *         ou se seu pinCount já for zero.
     */
    bool unpin(std::uint32_t pageId, bool isDirty);
        /**
     * Cria no buffer uma pagina nova e vazia com o pageId informado, sem
     * consultar o disco. A pagina é inicializada, marcada como suja (para que o
     * primeiro descarte a grave) e retornada fixada (pinCount = 1).
     *
     * @return Ponteiro para a pagina; nullptr se o pageId já estiver no buffer,
     *         se todos os frames estiverem pinados, se a gravação de uma pagina
     *         suja a ser substituída falhar ou se faltar memória.
     */
    Page* newPage(std::uint32_t pageId);

    /**
     * Remove a pagina do buffer SEM gravá-la no disco (usado quando a pagina foi
     * liberada e seu conteúdo não importa mais).
     *
     * @return true se a pagina foi descartada ou não estava no buffer;
     *         false se ela estiver fixada (continua em uso).
     */
    bool discard(std::uint32_t pageId);

private:
    struct Frame {
        Page          page;
        std::uint32_t pageId   = 0;
        std::uint32_t pinCount = 0;
        bool          dirty    = false;
        bool          inUse    = false;                 // frame contém uma pagina válida
        std::list<std::size_t>::iterator lruPosition;   // válido só se pinCount == 0 e inUse
    };

    static constexpr std::size_t NO_FRAME = static_cast<std::size_t>(-1);

    /** Retorna um frame livre, substituindo uma pagina se preciso; NO_FRAME se impossível. */
    std::size_t acquireFrame();

    /** Grava (se suja) e remove a pagina do frame, deixando-o livre. */
    bool evictFrame(std::size_t frameIndex);

    /** Incrementa o pinCount do frame, removendo-o da lista LRU se necessário. */
    void pinFrame(std::size_t frameIndex);

    DiskManager&                                  diskManager_;
    std::vector<Frame>                            frames_;
    std::unordered_map<std::uint32_t, std::size_t> pageTable_; // pageId -> índice do frame
    std::vector<std::size_t>                      freeFrames_;
    std::list<std::size_t>                        lruList_;   // não pinados; frente = menos recente
};

#endif // PAGE_BUFFER_HPP