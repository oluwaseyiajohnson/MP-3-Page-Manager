#include "assert.H"
#include "exceptions.H"
#include "console.H"
#include "paging_low.H"
#include "page_table.H"

PageTable * PageTable::current_page_table = nullptr;
unsigned int PageTable::paging_enabled = 0;
ContFramePool * PageTable::kernel_mem_pool = nullptr;
ContFramePool * PageTable::process_mem_pool = nullptr;
unsigned long PageTable::shared_size = 0;



void PageTable::init_paging(ContFramePool * _kernel_mem_pool,
                            ContFramePool * _process_mem_pool,
                            const unsigned long _shared_size)
{
   kernel_mem_pool = _kernel_mem_pool;
   process_mem_pool = _process_mem_pool;
   shared_size = _shared_size;
   Console::puts("Initialized Paging System\n");
}

PageTable::PageTable()
{
   unsigned long page_dir_frame = kernel_mem_pool->get_frames(1);
   page_directory = (unsigned long *)(page_dir_frame * PAGE_SIZE);
   memset(page_directory, 0, PAGE_SIZE);//Holds PBTR

   unsigned long page_table_frame = kernel_mem_pool->get_frames(1);
   unsigned long *page_table = (unsigned long *)(page_table_frame * PAGE_SIZE);
   memset(page_table, 0, PAGE_SIZE);//Holds PTEs
    
    unsigned long address = 0;
    for (int i = 0; i < 1024; i++) {
        page_table[i] = (address | 3);//sets bits for present and rw
        address += PAGE_SIZE;
    }//Map first 4MB
    
    page_directory[0] = ((page_table_frame * PAGE_SIZE) | 3);
    
    page_directory[1023] = ((page_dir_frame * PAGE_SIZE) | 3);//loop last entry to top

   Console::puts("Constructed Page Table object\n");
}


void PageTable::load()
{
   current_page_table = this;
   write_cr3((unsigned long)page_directory);
   Console::puts("Loaded page table\n");
}

void PageTable::enable_paging()
{
    paging_enabled = 1;
    unsigned long cr0 = read_cr0();
    write_cr0(cr0 | 0x80000000);
    Console::puts("Paging enabled\n");
}

void PageTable::handle_fault(REGS * _r)
{
   unsigned long fault_addr = read_cr2();
   unsigned long pd_index = fault_addr >> 22;
   unsigned long pt_index = (fault_addr >> 12) & 0x3FF;
   unsigned long *page_table;
   
   //` Check if page table is present
   // If not, allocate a new page table from kernel pool
   // and update page directory
   // If yes, get the page table address from page directory
   if (!(current_page_table->page_directory[pd_index] & 1)) {

      unsigned long pt_frame = kernel_mem_pool->get_frames(1);
      page_table = (unsigned long *)(pt_frame * PAGE_SIZE);
      memset(page_table, 0, PAGE_SIZE);
      current_page_table->page_directory[pd_index] = 
         ((pt_frame * PAGE_SIZE) | 3);
   } else {
      page_table = (unsigned long *)(current_page_table->page_directory[pd_index] & 0xFFFFF000);
   }
   
   // Allocate a frame for the faulting page from process pool
   unsigned long frame = process_mem_pool->get_frames(1);
   page_table[pt_index] = ((frame * PAGE_SIZE) | 3);
   
   Console::puts("handled page fault\n");
}

