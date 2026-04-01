#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/sysbus.h"
#include "hw/sparc/banana_spw.h"
#include "exec/cpu-common.h"
#include "hw/irq.h"
#include "banana_spw_grspw2_utilities.h"
#include <sys/socket.h>
#include <netinet/in.h>

inline void banana_spw_log_lock(struct BananaSpwState *s)
{
	while(s->mutex==0){}
	s->mutex=0;
}
inline void banana_spw_log_unlock(struct BananaSpwState *s)
{
	s->mutex=1;
}
void banana_spw_log_mess_save(struct BananaSpwState *s)
{
	s->log_file = fopen(s->log_file_name, "a");
	fprintf(s->log_file, "%s", s->messanges[s->log_read_i].mess);
	fprintf(s->log_file, "\n");
	fclose(s->log_file);
	s->log_read_i++;
}

void swap_32ui(uint32_t *a)
{
	uint32_t b=0;
	b+=((*a) & 0b11111111)<<24;
	*a>>=8;
	b+=((*a) & 0b11111111)<<16;
	*a>>=8;
	b+=((*a) & 0b11111111)<<8;
	*a>>=8;
	b+=*a;
	*a=b;
}

void banana_spw_dma_transmit(struct BananaSpwState *s)
{
	//WRITE_REG(s->status_interrupt, ONES(21,23), 3<<21);
	banana_spw_log_lock(s);
	uint32_t transmit_registers_address = (s->dma.transmit_descriptor_address) & ONES(10, 31);
	uint32_t transmit_registers_address_offset=0;
	struct BananaSpwTransmitDescriptor transmit_registers;
	//printf("qemu jajco 0x%x\n", transmit_registers_address);

	for(;transmit_registers_address_offset<(1<<10);transmit_registers_address_offset+=sizeof(struct BananaSpwTransmitDescriptor))
	{
		cpu_physical_memory_read(
					transmit_registers_address + transmit_registers_address_offset,
					&transmit_registers, 
					sizeof(struct BananaSpwTransmitDescriptor));
					
		swap_32ui(&transmit_registers.configurations.defaultt);
		swap_32ui(&transmit_registers.header_address);
		swap_32ui(&transmit_registers.data_len);
		swap_32ui(&transmit_registers.data_address);
		//printf("qemu jajco 0x%x - 0x%x - 0x%x - 0x%x\n",
		//transmit_registers.configurations,
		//transmit_registers.header_address,
		//transmit_registers.data_len,
		//transmit_registers.data_address);
		
		if(BIT_AT(transmit_registers.configurations.defaultt, 12)==1) 
		{
			WRITE_REG(s->dma.transmit_descriptor_address, ONES(4,9), transmit_registers_address_offset<<4); //Which register we currently working on;
			
			s->log_file = fopen(s->log_file_name, "a");
			fprintf(s->log_file, "--TRANSMIT--\n");
			s->tmp=transmit_registers.data_len;
			
			if(BIT_AT(transmit_registers.configurations.defaultt, 16))
			{
				s->tmp+=transmit_registers.configurations.head_len.head_len;
				
				
				fprintf(s->log_file, "header - 0x");
				for(uint32_t i=0;i<(transmit_registers.configurations.defaultt%(1<<8));i++) //read data from data descriptor
				{
					uint8_t data;
					cpu_physical_memory_read(transmit_registers.header_address+i, &data, 1);
					fprintf(s->log_file, "%.2x", data);
					if(send(s->client_fd, &data, 1, 0)!=1)
					{
						printf("qemu transmit error\n");
						s->client_connected=false;
					}
					/* TODO do something with data*/
				}
				fprintf(s->log_file, "\n");
			}
			else
			{
				
			}
			
			fprintf(s->log_file, "data - 0x");
			for(uint32_t i=0;i<transmit_registers.data_len;i++)
			{
				uint8_t data;
				cpu_physical_memory_read(transmit_registers.data_address+i, &data, 1);
				fprintf(s->log_file, "%.2x", data);
				if(!send(s->client_fd, &data, 1, 0))
				{
					s->client_connected=false;
				}
				
				/* TODO do something with data*/
			}
			fprintf(s->log_file, "\n");
			
			RESET_BIT(transmit_registers.configurations.defaultt, 12); //reset enable
			SET_BIT(s->dma.control_status, GRSPW2_CONTROL_DMA_PS_BIT);
			//printf("qemu - jajco %u, %u\n", BIT_AT(transmit_registers.configurations, 14), BIT_AT(s->dma.control_status, GRSPW2_CONTROL_DMA_TI_BIT));
			if(BIT_AT(transmit_registers.configurations.defaultt, 14) && BIT_AT(s->dma.control_status, GRSPW2_CONTROL_DMA_TI_BIT))
			{
			
				//printf("qemu - jajco %u, %u\n", BIT_AT(transmit_registers.configurations, 14), BIT_AT(s->dma.control_status, GRSPW2_CONTROL_DMA_TI_BIT));
			
    			//qemu_set_irq(s->irq, 1);
				//qemu_irq_pulse(s->irq);
				fprintf(s->log_file, "interrupt\n");
				//TODO interrupt
			}
			swap_32ui(&transmit_registers.configurations.defaultt);
			swap_32ui(&transmit_registers.header_address);
			swap_32ui(&transmit_registers.data_len);
			swap_32ui(&transmit_registers.data_address);
			cpu_physical_memory_write(transmit_registers_address + transmit_registers_address_offset,
									 &transmit_registers,
									  sizeof(struct BananaSpwTransmitDescriptor));
			fclose(s->log_file);
			//if(!send(s->client_fd, ";;;", 3, 0))
			//{
			//	s->client_connected=false;
			//}
		}
		else
		{
			break;
		}
	}
	RESET_BIT(s->dma.control_status, GRSPW2_CONTROL_DMA_TE_BIT);
	banana_spw_log_unlock(s);
	//WRITE_REG(s->status_interrupt, ONES(21,23), 5<<21);
}

void banana_spw_dma_receive_select_descriptor(struct BananaSpwState *s)
{
	uint32_t receive_registers_address = (s->dma.receive_descriptor_address);
	uint32_t receive_registers_address_offset=0;
	for(;receive_registers_address_offset<(1<<10);receive_registers_address_offset+=sizeof(struct BananaSpwReceiveDescriptor))
	{
		cpu_physical_memory_read(
			receive_registers_address + receive_registers_address_offset,
			&(s->receive_descriptor), 
			sizeof(struct BananaSpwReceiveDescriptor));
			
		swap_32ui(&(s->receive_descriptor.configurations));
		swap_32ui(&(s->receive_descriptor.packet_address));
		
		//printf("qemu - jajco 0x%x, 0x%x, 0x%x\n", receive_registers_address + receive_registers_address_offset, receive_registers.configurations, receive_registers.packet_address);
		if(BIT_AT(s->receive_descriptor.configurations, 25)==1 && s->receive_descriptor.packet_address!=0)
		{
			break;
		}
	}
	
	//if no usable descriptor found
	if(BIT_AT(s->receive_descriptor.configurations, 25)==0)
	{
		//it is huj
		//TODO do somethin when 12th bit in DMA control register is set, otherwise olej this
		return;
	}
	else
	{
		//printf("qemu receive descriptor before 0x%x\n", s->dma.receive_descriptor_address);
		WRITE_REG(s->dma.receive_descriptor_address, ONES(3,9), receive_registers_address_offset);
		printf("qemu receive descriptor 0x%x\n", s->dma.receive_descriptor_address);
	}
	
}

void banana_spw_dma_receive_write_data(struct BananaSpwState *s)
{
		//printf("qemu jajco %c\n", s->socket_buffer);
		//printf("qemu jajco2 %u\n", s->socket_mess_bytes_received);
		cpu_physical_memory_write((s->receive_descriptor.packet_address)+(s->socket_mess_bytes_received), &(s->socket_buffer), 1);
		s->socket_mess_bytes_received++;
		
}

void banana_spw_dma_receive_finish(struct BananaSpwState *s)
{
	if(BIT_AT(s->receive_descriptor.configurations, 2) & BIT_AT(s->dma.control_status, GRSPW2_CONTROL_DMA_RI_BIT)) //checking for interruption enabling
	{
		fprintf(s->log_file, "interrupt\n");
		//qemu_irq_pulse(s->irq);
		//TODO Interrupt
	}
	//printf("qemu receive finish 0x%x\n", s->dma.receive_descriptor_address);
	WRITE_REG(s->receive_descriptor.configurations, ONES(0, 24), s->socket_mess_size); //inform about package length
	//printf("qemu packet len - %u\n", packet_len); 
	RESET_BIT(s->receive_descriptor.configurations, 25); //set flag in descriptor to disactivate
	//printf("qemu jajco - 0x%x\n", receive_registers.configurations);
	swap_32ui(&s->receive_descriptor.configurations);
	swap_32ui(&s->receive_descriptor.packet_address);
	cpu_physical_memory_write(s->dma.receive_descriptor_address,
								&s->receive_descriptor,
								sizeof(struct BananaSpwReceiveDescriptor)); //write data do receive descriptor
	WRITE_REG(s->dma.receive_descriptor_address, ONES(3,9), 0);
	SET_BIT(s->dma.control_status, GRSPW2_CONTROL_DMA_PR_BIT); //flag to inform packet has been received
	
}

void *banana_spw_independent_thread(BananaSpwState *s)
{
	int opt = 1;
	socklen_t addrlen = sizeof(s->address);
	s->server_fd = socket(AF_INET, SOCK_STREAM, 0);
	setsockopt(s->server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt));
	fcntl(s->server_fd, F_SETFL, fcntl(s->server_fd, F_GETFL)|(O_NONBLOCK));
	s->address.sin_family=AF_INET;
	s->address.sin_addr.s_addr=INADDR_ANY;
	s->address.sin_port=htons(8100+s->id);
	bind(s->server_fd, (struct sockaddr*)&s->address,
	             sizeof(s->address));
	
	while(true)
	{
		/*
		if(((BananaSpwState *)arg)->comm==0x1)
		{
			uint8_t data[] = "hello";
			banana_spw_dma_receive(arg, data, sizeof(data));
			((BananaSpwState *)arg)->comm=0x0;
		}
		*/
		//trying to connect
		if(s->client_connected==false)
		{
			fcntl(s->server_fd, F_SETFL, fcntl(s->server_fd, F_GETFL)&(~O_NONBLOCK));
			
			printf("qemu grspw2 %u listen\n", s->id);
			if(listen(s->server_fd, 3)==0)
			{
				s->client_fd=accept(s->server_fd, (struct sockaddr*)&(s->address), &addrlen);
				s->client_connected=true;
				printf("qemu grspw%u socket connect\n", s->id);
			}
			fcntl(s->server_fd, F_SETFL, fcntl(s->server_fd, F_GETFL)|(O_NONBLOCK));
			fcntl(s->client_fd, F_SETFL, fcntl(s->client_fd, F_GETFL)|(O_NONBLOCK));
		}
		//if something is receiving
		if(read(s->client_fd, &(s->socket_buffer), 1)==1)
		{
			//printf("qemu jajco3\n");
			switch(s->socket_receive_status)
			{
				case e_socket_status_receive_0:
					s->socket_mess_size=(s->socket_buffer)<<16;
					s->socket_receive_status=e_socket_status_receive_1;
					break;
				case e_socket_status_receive_1:
					s->socket_mess_size|=(s->socket_buffer)<<8;
					s->socket_receive_status=e_socket_status_receive_2;
					break;
				case e_socket_status_receive_2:
					s->socket_mess_size|=(s->socket_buffer);
					s->socket_receive_status=e_socket_status_receive_data;
					banana_spw_dma_receive_select_descriptor(s);
					break;
				case e_socket_status_receive_data:
					banana_spw_dma_receive_write_data(s);
					if(s->socket_mess_size==s->socket_mess_bytes_received)
					{
						s->socket_mess_bytes_received=0;
						banana_spw_dma_receive_finish(s);
						s->socket_receive_status=e_socket_status_receive_0;
					}
					break;
			}
		}
		//if leon3 is transmitting
		if(BIT_AT(s->dma.control_status, GRSPW2_CONTROL_DMA_TE_BIT)==1)
		{
			printf("qemu grspw%u socket transmit\n", s->id);
			banana_spw_dma_transmit(s);
		}
		
		//printf("qemu GRSPW%u loop\n", s->id);
		if(s->log_read_i!=s->log_write_i)
		{
			banana_spw_log_mess_save(s);
		}
	}
}

static uint64_t banana_spw_read(BananaSpwState *s, hwaddr addr, unsigned int size)
{
	if(size!=4)
	{
		return 0;
	}
	//BananaSpwState *s = opaque;
	//printf("qemu grspw%u, addr %lx\n", s->id, addr);
	uint32_t data=0;
	switch (addr) 
	{
	case REG_GRSPW2_CONTROL:
		data = s->control;
		break;
	case REG_GRSPW2_STATUS_INTERRUPT:
		data = s->status_interrupt;
		break;
	case REG_GRSPW2_NODE_ADDRESS:
		data = s->node_address;
		break;
	case REG_GRSPW2_CLOCK_DIVISOR:
		data = s->clock_divisor;
		break;
	case REG_GRSPW2_DESTINATION_KEY:
		data = s->destination_key;
		break;
	case REG_GRSPW2_TIME:
		data = s->time;
		break;
	case REG_GRSPW2_DMA_CONTROL:
		data = s->dma.control_status;
		break;
	case REG_GRSPW2_DMA_RX_MAX_LEN:
		data = s->dma.rx_max_lenght;
		break;
	case REG_GRSPW2_DMA_TRANSMIT_DESCRIPTION_ADDRESS:
		data = s->dma.transmit_descriptor_address;
		break;
	case REG_GRSPW2_DMA_RECEIVE_DESCRIPTION_ADDRESS:
		data = s->dma.receive_descriptor_address;
		break;
	case REG_GRSPW2_DMA_ADDRESS_REGISTER:
		data = s->dma.address_register;
		break;
	default:
		break;
	}

	banana_spw_log_lock(s);
	s->messanges[s->log_write_i].size = asprintf(&(s->messanges[s->log_write_i].mess), "--READ--");
	s->log_write_i++;
	s->messanges[s->log_write_i].size = asprintf(&(s->messanges[s->log_write_i].mess), "address - 0x%x", (uint32_t)addr);
	s->log_write_i++;
	s->messanges[s->log_write_i].size = asprintf(&(s->messanges[s->log_write_i].mess), "value - 0x%x", (uint32_t)data);
	s->log_write_i++;
	banana_spw_log_unlock(s);
	return data;
}

static void banana_spw_write(BananaSpwState *s, hwaddr addr, uint64_t data, unsigned int size)
{
	if(size!=4)
	{
		return;
	}
	//BananaSpwState *s = opaque;

	//printf("qemu grspw%u, addr %lx, value %lx\n", s->id, addr, data);
	switch (addr) 
	{
	case REG_GRSPW2_CONTROL:
		WRITE_REG(s->control, REG_GRSPW2_CONTROL_WRITE_MASK, data);
		break;
	case REG_GRSPW2_STATUS_INTERRUPT:
		WRITE_REG(s->status_interrupt, REG_GRSPW2_STATUS_INTERRUPT_WRITE_MASK, data);
		break;
	case REG_GRSPW2_NODE_ADDRESS:
		WRITE_REG(s->node_address, REG_GRSPW2_NODE_ADDRESS_WRITE_MASK, data);
		break;
	case REG_GRSPW2_CLOCK_DIVISOR:
		WRITE_REG(s->clock_divisor, REG_GRSPW2_CLOCK_DIVISOR_WRITE_MASK, data);
		break;
	case REG_GRSPW2_DESTINATION_KEY:
		WRITE_REG(s->destination_key, REG_GRSPW2_DESTINATION_WRITE_MASK, data);
		break;
	case REG_GRSPW2_TIME:
		WRITE_REG(s->time, REG_GRSPW2_TIME_WRITE_MASK, data);
		break;
	case REG_GRSPW2_DMA_CONTROL:
		WRITE_REG(s->dma.control_status, REG_GRSPW2_DMA_CONTROL_WRITE_MASK, data&(~((1<<5)|(1<<6)|(1<<7)|(1<<8))));
		break;
	case REG_GRSPW2_DMA_RX_MAX_LEN:
		WRITE_REG(s->dma.rx_max_lenght, REG_GRSPW2_DMA_RX_MAX_LEN_WRITE_MASK, data);
		break;
	case REG_GRSPW2_DMA_TRANSMIT_DESCRIPTION_ADDRESS:
		WRITE_REG(s->dma.transmit_descriptor_address, REG_GRSPW2_DMA_TRANSMIT_DESCRIPTION_WRITE_MASK, data);
		break;
	case REG_GRSPW2_DMA_RECEIVE_DESCRIPTION_ADDRESS:
		WRITE_REG(s->dma.receive_descriptor_address, REG_GRSPW2_DMA_RECEIVE_DESCRIPTION_WRITE_MASK, data);
		break;
	case REG_GRSPW2_DMA_ADDRESS_REGISTER:
		WRITE_REG(s->dma.address_register, REG_GRSPW2_DMA_ADDRESS_REGISTER_WRITE_MASK, data);
		break;
	//case REG_GRSPW2_QEMU_TRANSMIT_MESSAGE:
		//s->comm=data;
		break;
	default:
		break;
	}
	banana_spw_log_lock(s);
	s->messanges[s->log_write_i].size = asprintf(&(s->messanges[s->log_write_i].mess), "--WRITE--");
	s->log_write_i++;
	s->messanges[s->log_write_i].size = asprintf(&(s->messanges[s->log_write_i].mess), "address - 0x%x", (uint32_t)addr);
	//printf("qemu mess - %s\n", s->messanges[s->log_write_i].mess);
	s->log_write_i++;
	s->messanges[s->log_write_i].size = asprintf(&(s->messanges[s->log_write_i].mess), "value - 0x%x", (uint32_t)data);
	//printf("qemu mess - %s\n", s->messanges[s->log_write_i].mess);
	s->log_write_i++;
	banana_spw_log_unlock(s);
}

static const MemoryRegionOps banana_spw_ops = {
	.read = (uint64_t (*)(void *, hwaddr,  unsigned int))banana_spw_read,
	.write = (void (*)(void *, hwaddr,  uint64_t,  unsigned int))banana_spw_write,
	.endianness = DEVICE_NATIVE_ENDIAN,
};

static uint8_t grspw2_ids=0;
static void banana_spw_class_realize(DeviceState *obj, Error **errp)
{
	BananaSpwState *s = BANANA_SPW(obj);
	SysBusDevice *sbd = SYS_BUS_DEVICE(obj);

	/* allocate memory map region */
	memory_region_init_io(&s->iomem, OBJECT(s), &banana_spw_ops, s, TYPE_BANANA_SPW, 0x100);
	sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->iomem);
	sysbus_init_irq(sbd, &s->irq);
	//sysbus_connect_irq(sbd, grspw2_ids, s->irq);
	//sysbus_connect_irq(SYS_BUS_DEVICE(obj), LEON3_GRSPW2_IRQ_BASE+grspw2_ids, s->irq);

	s->id=grspw2_ids;
	sprintf(s->log_file_name, "GRSPW%u.log", grspw2_ids);
	s->log_file = fopen(s->log_file_name, "w");
	fprintf(s->log_file, "--START--\n");
	fclose(s->log_file);
	//registers
	if(grspw2_ids==0 || grspw2_ids==1)
		s->control = 1<<31;
	else
		s->control = 0;
	s->status_interrupt = 0;//(5<<21);
	s->node_address = 0;
	s->clock_divisor = 0;
	s->destination_key = 0;
	s->time = 0;
	s->dma.control_status = 0;
	s->dma.rx_max_lenght = 0;
	s->dma.transmit_descriptor_address = 0;
	s->dma.receive_descriptor_address = 0;
	s->dma.address_register = 0;
	
	//synchronization
	//s->comm=0;
	s->log_write_i=0;
	s->log_read_i=0;
	s->mutex=1;
	
	//socket
	s->client_connected=false;
	s->socket_receive_status=e_socket_status_receive_0;
	s->socket_mess_size=0;

	//start thread
	pthread_create(&(s->thread), NULL, (void * (*)(void *))banana_spw_independent_thread, s);
	//increment index for next space wire
	grspw2_ids++;
}

static void banana_spw_class_init(ObjectClass *klass, void *data)
{
	DeviceClass *dc = DEVICE_CLASS(klass);
	dc->realize=banana_spw_class_realize;
}

/* create a new type to define the info related to our device */
static const TypeInfo banana_spw_info = {
	.name = TYPE_BANANA_SPW,
	.parent = TYPE_SYS_BUS_DEVICE,
	.instance_size = sizeof(BananaSpwState),
	.class_init = banana_spw_class_init,
};

static void banana_spw_register_types(void)
{
    type_register_static(&banana_spw_info);
}

type_init(banana_spw_register_types)

/*
 * Create the Banana Spw device.
 */
DeviceState *banana_spw_create(hwaddr addr, uint32_t irq_nr, AHBPnp *ahb_pnp)
{
    //apb_pnp = GRLIB_APB_PNP(qdev_new(TYPE_GRLIB_APB_PNP));
    DeviceState *dev = qdev_new(TYPE_BANANA_SPW);
    sysbus_mmio_map(SYS_BUS_DEVICE(dev), grspw2_ids, addr);
    sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
	//sysbus_connect_irq(SYS_BUS_DEVICE(dev), 0, irq_nr);
    grlib_ahb_pnp_add_entry(ahb_pnp, addr, 0xFFF,
                           GRLIB_VENDOR_GAISLER, 0x29,
                           GRLIB_AHB_SLAVE, GRLIB_AHBMEM_AREA);
	//DeviceState *dev = qdev_new(TYPE_BANANA_SPW);
	//sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
	//sysbus_mmio_map(SYS_BUS_DEVICE(dev), 0, addr);
	//sysbus_connect_irq(SYS_BUS_DEVICE(dev), 0, irq_nr);
	return dev;
}
