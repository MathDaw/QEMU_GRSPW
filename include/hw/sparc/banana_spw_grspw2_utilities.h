
#include <pthread.h>

#define WRITE_REG(REG, MASK, DATA) REG=((uint32_t)(DATA) & (MASK))|(((REG) & ~(MASK)));
#define BIT_AT(REG, POS) ((REG>>POS)%2)
#define SET_BIT(REG, POS) REG |= (1<<POS);
#define RESET_BIT(REG, POS) REG &= ~(1<<POS);
#define ONES(FIRST, LAST) (((1<<(LAST-FIRST+1))-1)<<FIRST)
#define ZEROS(FIRST, LAST) (~ONES(FIRST, LAST))

#define REG_GRSPW2 (0x0)
#define REG_GRSPW2_CONTROL								(REG_GRSPW2+0x0)
#define REG_GRSPW2_STATUS_INTERRUPT						(REG_GRSPW2+0x4)
#define REG_GRSPW2_NODE_ADDRESS							(REG_GRSPW2+0x8)
#define REG_GRSPW2_CLOCK_DIVISOR						(REG_GRSPW2+0xC)
#define REG_GRSPW2_DESTINATION_KEY						(REG_GRSPW2+0x10)
#define REG_GRSPW2_TIME									(REG_GRSPW2+0x14)

#define REG_GRSPW2_DMA (REG_GRSPW2+0x20)
#define REG_GRSPW2_DMA_CONTROL							(REG_GRSPW2_DMA+0x0)
#define REG_GRSPW2_DMA_RX_MAX_LEN						(REG_GRSPW2_DMA+0x4)
#define REG_GRSPW2_DMA_TRANSMIT_DESCRIPTION_ADDRESS		(REG_GRSPW2_DMA+0x8)
#define REG_GRSPW2_DMA_RECEIVE_DESCRIPTION_ADDRESS		(REG_GRSPW2_DMA+0xC)
#define REG_GRSPW2_DMA_ADDRESS_REGISTER					(REG_GRSPW2_DMA+0x10)

#define REG_GRSPW2_CONTROL_WRITE_MASK					(ONES(0,6)|ONES(8,11)|ONES(16,17)|ONES(20,21))
#define REG_GRSPW2_STATUS_INTERRUPT_WRITE_MASK			(ONES(0,4)|ONES(7,9)|ONES(21,23))
#define REG_GRSPW2_NODE_ADDRESS_WRITE_MASK				(ONES(0,15))
#define REG_GRSPW2_CLOCK_DIVISOR_WRITE_MASK				(ONES(0,15))
#define REG_GRSPW2_DESTINATION_WRITE_MASK				(ONES(0,7))
#define REG_GRSPW2_TIME_WRITE_MASK						(ONES(0,7))
#define REG_GRSPW2_DMA_CONTROL_WRITE_MASK				(ONES(0,16))
#define REG_GRSPW2_DMA_RX_MAX_LEN_WRITE_MASK			(ONES(0,24))
#define REG_GRSPW2_DMA_TRANSMIT_DESCRIPTION_WRITE_MASK	(ONES(10,31))
#define REG_GRSPW2_DMA_RECEIVE_DESCRIPTION_WRITE_MASK	(ONES(10,31))
#define REG_GRSPW2_DMA_ADDRESS_REGISTER_WRITE_MASK		(ONES(0,15))


//#define REG_GRSPW2_STATUS_INTERRUPT_WRITE_MASK			(ONES(0,4)|ONES(7,9)|ONES(21,23))

enum GRSPW2_CONTROL_BITS
{
	GRSPW2_CONTROL_LD_BIT=0,
	GRSPW2_CONTROL_LS_BIT,
	GRSPW2_CONTROL_AS_BIT,
	GRSPW2_CONTROL_IE_BIT,
	GRSPW2_CONTROL_TI_BIT,
	GRSPW2_CONTROL_PM_BIT,
	GRSPW2_CONTROL_RS_BIT,
	GRSPW2_CONTROL_RES_1,
	GRSPW2_CONTROL_TQ_BIT,
	GRSPW2_CONTROL_LI_BIT,
	GRSPW2_CONTROL_TT_BIT,
	GRSPW2_CONTROL_TR_BIT,
	GRSPW2_CONTROL_RES_2,
	GRSPW2_CONTROL_RES_3,
	GRSPW2_CONTROL_RES_4,
	GRSPW2_CONTROL_RES_5,
	GRSPW2_CONTROL_RE_BIT,
	GRSPW2_CONTROL_RD_BIT,
	GRSPW2_CONTROL_RES_6,
	GRSPW2_CONTROL_RES_7,
	GRSPW2_CONTROL_NP_BIT,
	GRSPW2_CONTROL_PS_BIT,
	GRSPW2_CONTROL_RES_8,
	GRSPW2_CONTROL_RES_9,
	GRSPW2_CONTROL_RES_10,
	GRSPW2_CONTROL_RES_11,
	GRSPW2_CONTROL_PO_BIT,
	GRSPW2_CONTROL_NCH_0_BIT,
	GRSPW2_CONTROL_NCH_1_BIT,
	GRSPW2_CONTROL_RC_BIT,
	GRSPW2_CONTROL_RX_BIT,
	GRSPW2_CONTROL_RA_BIT,
};

enum GRSPW2_STATUS_BITS
{
	GRSPW2_STATUS_TO_BIT=0,
	GRSPW2_STATUS_CE_BIT,
	GRSPW2_STATUS_ER_BIT,
	GRSPW2_STATUS_DR_BIT,
	GRSPW2_STATUS_PR_BIT,
	GRSPW2_STATUS_RES_0,
	GRSPW2_STATUS_RES_1,
	GRSPW2_STATUS_IA_BIT,
	GRSPW2_STATUS_EE_BIT,
	GRSPW2_STATUS_AP_BIT,
};

enum GRSPW2_CONTROL_DMA_BITS
{
	GRSPW2_CONTROL_DMA_TE_BIT=0,
	GRSPW2_CONTROL_DMA_RE_BIT,//1
	GRSPW2_CONTROL_DMA_TI_BIT,//2
	GRSPW2_CONTROL_DMA_RI_BIT,//3
	GRSPW2_CONTROL_DMA_AI_BIT,//4
	GRSPW2_CONTROL_DMA_PS_BIT,//5
	GRSPW2_CONTROL_DMA_PR_BIT,//6
	GRSPW2_CONTROL_DMA_TA_BIT,//7
	GRSPW2_CONTROL_DMA_RA_BIT,//8
	GRSPW2_CONTROL_DMA_AT_BIT,
	GRSPW2_CONTROL_DMA_RX_BIT,
	GRSPW2_CONTROL_DMA_RD_BIT,
	GRSPW2_CONTROL_DMA_NS_BIT,
	GRSPW2_CONTROL_DMA_EN_BIT,
	GRSPW2_CONTROL_DMA_SA_BIT,
	GRSPW2_CONTROL_DMA_SP_BIT,
	GRSPW2_CONTROL_DMA_LE_BIT,
};

struct BananaSpwTransmitDescriptor
{
	union
	{
		uint32_t defaultt;
		struct
		{
			uint8_t confs[3];
			uint8_t head_len;
		} head_len;
	} configurations;
	uint32_t header_address;
	uint32_t data_len;
	uint32_t data_address;
};

struct BananaSpwReceiveDescriptor
{
	uint32_t configurations;
	uint32_t packet_address;
};

struct GRSPW2DMARegs
{
	uint32_t control_status;
	uint32_t rx_max_lenght;
	uint32_t transmit_descriptor_address;
	uint32_t receive_descriptor_address;
	uint32_t address_register;
};

enum socket_receive_status_e
{
	e_socket_status_receive_0,
	e_socket_status_receive_1,
	e_socket_status_receive_2,
	e_socket_status_receive_data,
};

struct messages_s
{
	char *mess;
	uint32_t size;
};

struct BananaSpwState
{
    SysBusDevice parent_obj;
    MemoryRegion iomem;
    qemu_irq irq;
	uint32_t control;
	uint32_t status_interrupt;
	uint32_t node_address;
	uint32_t clock_divisor;
	uint32_t destination_key;
	uint32_t time;//14
	struct GRSPW2DMARegs dma;
	uint32_t id;
	
	struct BananaSpwReceiveDescriptor receive_descriptor;
	struct BananaSpwTransmitDescriptor transmit_descriptor;
	
	FILE* log_file;
	char log_file_name[32];
	uint32_t mutex;
	pthread_t thread;
	struct messages_s messanges[1024];
	uint32_t log_read_i;
	uint32_t log_write_i;

	
	bool client_connected;
	enum socket_receive_status_e socket_receive_status;
	struct sockaddr_in address;
	int client_fd;
	int server_fd;
	uint32_t socket_mess_bytes_received;
	uint32_t socket_mess_size;
	uint32_t socket_buffer;
	
	int tmp;
	
};

void swap_32ui(uint32_t *a);
void banana_spw_dma_transmit(struct BananaSpwState *s);
void banana_spw_log_mess_save(struct BananaSpwState *s);
void banana_spw_dma_receive_select_descriptor(struct BananaSpwState *s);
void banana_spw_dma_receive_write_data(struct BananaSpwState *s);
void banana_spw_dma_receive_finish(struct BananaSpwState *s);
void *banana_spw_independent_thread(BananaSpwState *s);