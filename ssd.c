/*****************************************************************************************************************************
This project was supported by the National Basic Research 973 Program of China under Grant No.2011CB302301
Huazhong University of Science and Technology (HUST)   Wuhan National Laboratory for Optoelectronics

File: ssd.c
Author: Hu Yang		Version: 2.1	Date:2011/12/02
Description: 

History:
<contributor>     <time>        <version>       <desc>                   <e-mail>
Yang Hu	        2009/09/25	      1.0		    Creat SSDsim       yanghu@foxmail.com
                2010/05/01        2.x           Change 
Zhiming Zhu     2011/07/01        2.0           Change               812839842@qq.com
Shuangwu Zhang  2011/11/01        2.1           Change               820876427@qq.com
Chao Ren        2011/07/01        2.0           Change               529517386@qq.com
Hao Luo         2011/01/01        2.0           Change               luohao135680@gmail.com
*****************************************************************************************************************************/
#include "ssd.h"
#include "hash.h"
//#include "layer_weight.h"
int index1 = 0, index2 = 0, index3 = 0, RRcount = 0;
float aveber=0;

void init_valid(struct ssd_info *ssd){
		unsigned int i, j, k, l, m, n;	
		unsigned int lpn = 0;
		unsigned int lsn = 100000;
		unsigned int ppn, full_page;
		int sub_size = 8;
		//init valid pages
		for (i = 0; i < ssd->parameter->channel_number; i++)
		{
			for (j = 0; j < ssd->parameter->chip_num / ssd->parameter->channel_number; j++)
			{
				for (k = 0; k < ssd->parameter->die_chip; k++)
				{
					for (l = 0; l < ssd->parameter->plane_die; l++)
					{
						for (m = 0; m < ssd->parameter->block_plane; m++)
						{
							for (n = 0; n < 0.30 * ssd->parameter->page_block; n++)
							{
	
								lpn = lsn / ssd->parameter->subpage_page;
								ppn = find_ppn(ssd, i, j, k, l, m, n);
								//modify state
								ssd->dram->map->map_entry[lpn].pn = ppn;
								ssd->dram->map->map_entry[lpn].state = set_entry_state(ssd, lsn, sub_size);   //0001
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].page_head[n].lpn = lpn;
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].page_head[n].valid_state = ssd->dram->map->map_entry[lpn].state;
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].page_head[n].free_state = ((~ssd->dram->map->map_entry[lpn].state) & full_page);
								//--
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].last_write_page++;
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].free_page_num--;
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].free_page--;
								if(ppn % 3 == 0)
									ssd->free_lsb_count--;
								if(ppn % 3 == 2)
									ssd->free_msb_count--;
								else 
									ssd->free_csb_count--;
								lsn++;
							}
						}
	
					}
				}
			}
		}
	

}

static unsigned long long *allocate_page_table(unsigned long long count,
                                               unsigned long long initial_value,
                                               char *name)
{
    unsigned long long *entries = malloc(count * sizeof(*entries));
    alloc_assert(entries, name);
    for (unsigned long long i = 0; i < count; ++i)
        entries[i] = initial_value;
    return entries;
}

void raid_init(struct ssd_info *ssd)
{
	struct parameter_value *p = ssd->parameter;
	unsigned long long pageNum = p->page_block * p->block_plane * p->plane_die *
	                             p->die_chip * p->chip_channel[0] * p->channel_number;
	unsigned long long chipNum = p->chip_channel[0] * p->channel_number;
	unsigned long long i;

	/* Channel and chip assignments are unknown until the first placement. */
	ssd->page2Channel = allocate_page_table(pageNum, -1, "ssd->page2Channel");
	ssd->page2Chip = allocate_page_table(pageNum, -1, "ssd->page2Chip");
	ssd->page2Trip = allocate_page_table(pageNum, 0, "ssd->page2Trip");
	ssd->footPrint_page = allocate_page_table(pageNum, 0, "ssd->footPrint_page");

	ssd->stripe.req = (struct StripeReq*)malloc(sizeof(struct StripeReq) * STRIPENUM);
	alloc_assert(ssd->stripe.req, "ssd->stripe.req");
	memset(ssd->stripe.req, 0, sizeof(struct StripeReq) * STRIPENUM);
	ssd->stripe.all = STRIPENUM;
	ssd->stripe.now = 0;
	ssd->stripe.check = 0;
	ssd->stripe.checkLpn = ((ssd->parameter->subpage_page*ssd->parameter->page_block*ssd->parameter->block_plane*ssd->parameter->plane_die*ssd->parameter->die_chip*(ssd->parameter->chip_num)));
    ssd->stripe.checkLpn /= ssd->parameter->subpage_page;
	ssd->stripe.checkLpn *= (1-ssd->parameter->overprovide);
	ssd->stripe.checkLpn = ssd->stripe.checkLpn * (STRIPENUM - 1) / STRIPENUM;
	ssd->stripe.checkLpn += 1;
	ssd->stripe.checkStart = ssd->stripe.checkLpn;
	ssd->stripe.nowStripe = 1;
	ssd->stripe.allStripe = pageNum;
	
	ssd->raidReq = malloc(sizeof(struct request));
	alloc_assert(ssd->raidReq, "ssd->raidReq");
	memset(ssd->raidReq, 0, sizeof(struct request));
	ssd->raidReq->subs = NULL;
	
	ssd->trip2Page = (struct RaidInfo*)malloc(ssd->stripe.allStripe * sizeof(struct RaidInfo));
	alloc_assert(ssd->trip2Page, "ssd->trip2Page");
	memset(ssd->trip2Page, 0, ssd->stripe.allStripe * sizeof(struct RaidInfo));
	for(i = 0; i < ssd->stripe.allStripe; i++){
		ssd->trip2Page[i].lpn = malloc(STRIPENUM * sizeof(unsigned int));
		alloc_assert(ssd->trip2Page[i].lpn, "ssd->trip2Page[i].lpn");
		memset(ssd->trip2Page[i].lpn, 0, STRIPENUM * sizeof(unsigned int));

		ssd->trip2Page[i].check = malloc(STRIPENUM * sizeof(int));
		alloc_assert(ssd->trip2Page[i].check, "ssd->trip2Page[i].check");
		memset(ssd->trip2Page[i].check, 0, STRIPENUM * sizeof(int));
		//ssd->trip2Page[i].PChannel = -1;
		ssd->trip2Page[i].nowChange = 0;
		ssd->trip2Page[i].allChange = 0;
		ssd->trip2Page[i].using = 0;
		ssd->trip2Page[i].location = NULL;
		ssd->trip2Page[i].readFlag = 0;
		ssd->trip2Page[i].changeQueuePos = malloc(STRIPENUM * sizeof(int));
		alloc_assert(ssd->trip2Page[i].changeQueuePos, "ssd->trip2Page[i].check");
		memset(ssd->trip2Page[i].changeQueuePos, 0, STRIPENUM * sizeof(int));
	}

	//ssd->preSubWriteLen = 1;
    ssd->preSubWriteLen = STRIPENUM*STRIPENUM*STRIPENUM + 1;
	ssd->preSubWriteNowPos = 0;
	ssd->preSubWriteLpn = malloc(ssd->preSubWriteLen * sizeof(unsigned long long));
	alloc_assert(ssd->preSubWriteLpn, "ssd->preSubWriteLpn");
	memset(ssd->preSubWriteLpn, 0, ssd->preSubWriteLen * sizeof(unsigned long long));
	
	ssd->chipWrite = malloc(sizeof(unsigned long long) * chipNum);
	alloc_assert(ssd->chipWrite, "ssd->chipWrite");
	for(i = 0; i < ssd->parameter->chip_channel[0] * ssd->parameter->channel_number; ++i){
		ssd->chipWrite[i] = 0;
	}
	ssd->channelWorkload = malloc(sizeof(unsigned long long) * ssd->parameter->channel_number);
	alloc_assert(ssd->channelWorkload, "channelWorkload");
	for(i = 0; i < ssd->parameter->channel_number; ++i){
		ssd->channelWorkload[i] = 0;
	}
	ssd->dataPlace = malloc(sizeof(unsigned long long) * ssd->parameter->channel_number);
	alloc_assert(ssd->dataPlace, "channelWorkload");
	for(i = 0; i < ssd->parameter->channel_number; ++i){
		ssd->dataPlace[i] = 0;
	}

	ssd->chipGc = malloc(sizeof(unsigned long long) * chipNum);
	alloc_assert(ssd->chipGc, "ssd->chipGc");
	for(i = 0; i < ssd->parameter->chip_channel[0] * ssd->parameter->channel_number; ++i){
		ssd->chipGc[i] = 0;
	}

	ssd->preRequestArriveTimeIndexMAX = 16;
	ssd->preRequestArriveTimeIndex = 0;
	ssd->preRequestArriveTime = malloc(sizeof(unsigned long long) * ssd->preRequestArriveTimeIndexMAX);
	alloc_assert(ssd->preRequestArriveTime, "ssd->preRequestArriveTime");
	memset(ssd->preRequestArriveTime, 0, sizeof(unsigned long long) * ssd->preRequestArriveTimeIndexMAX);
	
}

void compute_num(struct ssd_info *ssd){
	int channel = 0;
	int chip = 0;
	if(ssd->completed_request_count > ssd->total_request_num /2){
		int page_plane=0,page_die=0,page_chip=0;
		long long count = 0;
		long long i = 0, j =0;
		page_plane=ssd->parameter->page_block*ssd->parameter->block_plane;
		page_die=page_plane*ssd->parameter->plane_die;
		page_chip=page_die*ssd->parameter->die_chip;

		long long start = (channel * ssd->parameter->chip_channel[0] + chip);
		long long end = start + 1;
		start *= page_chip;
		end *= page_chip;

		for(i = 0; i < ssd->stripe.allStripe; i++){
			if(i >= ssd->stripe.nowStripe){
				break;
			}
			for(j = 0; j < STRIPENUM; ++j){
				int lpn = ssd->trip2Page[i].lpn[j];
				long long ppn = ssd->dram->map->map_entry[lpn].pn;
				if(ppn >= start && ppn <= end){
					count++;
					break;
				}				
			}
			
		}
		long long bufer_count = 0;
		struct buffer_group *buffer_node = ssd->dram->buffer->buffer_head;
		while(buffer_node){
			if(ssd->dram->map->map_entry[buffer_node->group].state != 0){
				long long ppn = ssd->dram->map->map_entry[buffer_node->group].pn;
				if(ppn >= start && ppn <= end){
					bufer_count++;
				}
			}
			buffer_node = buffer_node->LRU_link_next;
		}
		printf("count is %lld bufer_count is %lld\n", count, bufer_count);
		exit(0);
	}
}


void add_valid_date(struct ssd_info *ssd){
	int lpn = 1;
	unsigned int mask = ~(0xffffffff<<(ssd->parameter->subpage_page));
	unsigned int full_page;
	if(ssd->parameter->subpage_page == 32){
		full_page = 0xffffffff;
	}
	else{
		full_page=~(0xffffffff<<(ssd->parameter->subpage_page));
	}
	ssd->allPage = ((ssd->parameter->page_block)*(ssd->parameter->block_plane)*(ssd->parameter->plane_die)*(ssd->parameter->die_chip)*(ssd->parameter->chip_channel[0])*(ssd->parameter->channel_number));
	printf("rate %f\n", (double)ssd->allUsedPage / ssd->allPage);
	while(ssd->allUsedPage < ssd->allPage * 0.7){
		if(ssd->dram->map->map_entry[lpn].state==0){
			ssd->stripe.req[ssd->stripe.now].lpn = lpn;
			ssd->stripe.req[ssd->stripe.now].state = full_page;				
			ssd->stripe.req[ssd->stripe.now].req = ssd->raidReq;
			ssd->stripe.req[ssd->stripe.now].sub_size = size(full_page);
			ssd->stripe.req[ssd->stripe.now].full_page = full_page;
			if(++ssd->stripe.now == (ssd->stripe.all - 1)){
				//printf("add!!!!\n");
				unsigned int i, j;
				for(i = 0, j = 0; i < ssd->stripe.all; ++i){
					if(i == ssd->stripe.check){
						raid_pre_read(ssd, ssd->stripe.checkLpn * ssd->parameter->subpage_page, ssd->stripe.checkLpn, mask, full_page);

					}else{
						j %= (ssd->stripe.all - 1);
						if(ssd->stripe.req[j].req->operation != 0)
							printf("%d %d\n", j, ssd->stripe.req[j].req->operation);
						raid_pre_read(ssd, ssd->stripe.req[j].lpn * ssd->parameter->subpage_page, ssd->stripe.req[j].lpn, \
							ssd->stripe.req[j].sub_size, ssd->stripe.req[j].full_page);
						
						ssd->trip2Page[ssd->stripe.nowStripe].lpn[j] = ssd->stripe.req[j].lpn;
						ssd->trip2Page[ssd->stripe.nowStripe].check[j] = VAIL_DRAID;
						ssd->page2Trip[ssd->stripe.req[j].lpn] = ssd->stripe.nowStripe;
						ssd->stripe.req[j].state = 0;
						++j;
					}						
				}
						
				ssd->trip2Page[ssd->stripe.nowStripe].allChange = 0;
				ssd->trip2Page[ssd->stripe.nowStripe].nowChange = 0;
				ssd->trip2Page[ssd->stripe.nowStripe].using = 1;
				ssd->trip2Page[ssd->stripe.nowStripe].PChannel = ssd->trip2Page[ssd->stripe.nowStripe].location->channel;
				
				ssd->stripe.nowStripe++;
						
				ssd->stripe.now = 0;
				if(++ssd->stripe.checkChange / 2 == 1 && ssd->stripe.checkChange % 2 == 0){
					if(++ssd->stripe.check >= (ssd->stripe.all))
						ssd->stripe.check = 0;
					ssd->stripe.checkChange = 0;
				}
			}	
		}
		++lpn;
	}

}
/* Initialize the SSD, seed mappings for trace reads, replay the trace and report statistics. */
int  main(int argc, char* argv[])
{
	unsigned  int i,j,k;
	struct ssd_info *ssd;
	/*add by winks*/
	unsigned long mapSize = 0;
	/*end add*/

	#ifdef DEBUG
	printf("enter main\n"); 
	#endif

	ssd=(struct ssd_info*)malloc(sizeof(struct ssd_info));
	alloc_assert(ssd,"ssd");
	memset(ssd,0, sizeof(struct ssd_info));

	//***************************************************
	int sTIMES, speed_up;
	printf("Read parameters to the main function.\n");
	sscanf(argv[1], "%d", &speed_up);
	sscanf(argv[2], "%s", (char*)(ssd->tracefilename));
    sscanf(argv[3], "%d", &ssd->buffer_ratio);
	printf("Running trace file: %s.\n", ssd->tracefilename);
	
	//*****************************************************
	ssd=initiation(ssd);
	printf("Chip_channel: %d, %d\n", ssd->parameter->chip_channel[0],ssd->parameter->chip_num);

	raid_init(ssd);// Initialize stripe metadata.
	if(ssd->parameter->allocation_scheme==0 && ssd->parameter->dynamic_allocation == 2)
		pre_process_page_raid(ssd);// Seed mappings in RAID stripe order.

	else
		pre_process_page(ssd);
	get_data_distribute(ssd);

    int a= 0;
	printf("free_lsb: %ld, free_csb: %ld, free_msb: %ld\n", ssd->free_lsb_count, ssd->free_csb_count, ssd->free_msb_count);
	printf("Total request num: %ld.\n", ssd->total_request_num);
	for (i=0;i<ssd->parameter->channel_number;i++)
	{
		for (j=0;j<ssd->parameter->die_chip;j++)
		{
			for (k=0;k<ssd->parameter->plane_die;k++)
			{
				printf("%d,0,%d,%d:  %5d\n",i,j,k,ssd->channel_head[i].chip_head[0].die_head[j].plane_head[k].free_page);
			}
		}
	}
	printf("----------------------------------------\n");
	for (i=0;i<ssd->parameter->channel_number;i++)
	{
		for(int w = 0; w < ssd->parameter->chip_channel[0]; ++w)
			for (j=0;j<ssd->parameter->die_chip;j++)
			{
				for (k=0;k<ssd->parameter->plane_die;k++)
				{
					printf("%d,%d,%d,%d:  %5d\n",i,w,j,k,ssd->channel_head[i].chip_head[0].die_head[j].plane_head[k].free_page);
				}
			}
	}
	fprintf(ssd->outputfile,"\t\t\t\t\t\t\t\t\tOUTPUT\n");
	fprintf(ssd->outputfile,"****************** TRACE INFO ******************\n");

	if(speed_up<=0){
		printf("Parameter ERROR.\n");
		return 0;
		}
//	printf("RUN %d TIMES with %dx SPEED.\n", sTIMES,speed_up);
	if(ssd->parameter->fast_gc==1){
		printf("Fast GC is activated, %.2f:%.2f and %.2f:%.2f.\n",ssd->parameter->fast_gc_thr_1,ssd->parameter->fast_gc_filter_1,ssd->parameter->fast_gc_thr_2,ssd->parameter->fast_gc_filter_2);
		}
	printf("dr_switch: %d, dr_cycle: %d\n",ssd->parameter->dr_switch,ssd->parameter->dr_cycle);
	if(ssd->parameter->dr_switch==1){
		printf("Data Reorganization is activated, dr cycle is %d days.\n", ssd->parameter->dr_cycle);
		}
	printf("GC_hard threshold: %.2f.\n", ssd->parameter->gc_hard_threshold);
	ssd->speed_up = speed_up;
	ssd->cpu_current_state = CPU_IDLE;
	ssd->cpu_next_state_predict_time = -1;

	ssd=simulate(ssd);// Replay the trace.
    printf("create_patchs:%ld\n",ssd->create_patch);
    printf("complete_patchs:%ld\n",ssd->complete_patch);
    printf("patch_count:%ld\n",ssd->patch_count);
    printf("ssd1_count:%ld\n",ssd->ssd1_count);
    printf("ssd2_count:%ld\n",ssd->ssd2_count);
    printf("ssd3_count:%ld\n",ssd->ssd3_count);
    printf("ssd4_count:%ld\n",ssd->ssd4_count);
//    printf("new_write_time:%ld\n",ssd->new_write_time/ssd->new_write_count);
    printf("update_write_time:%ld\n",ssd->update_write_time/ssd->update_write_count);
    printf("ssd1_max:%ld\n",ssd->max_ssd1);
    printf("ssd2_max:%ld\n",ssd->max_ssd2);
    printf("ssd3_max:%ld\n",ssd->max_ssd3);
    printf("ssd4_max:%ld\n",ssd->max_ssd4);
    printf("ssd_channel_count:%ld\n",ssd->up_count);
    printf("trigger_count:%ld\n",ssd->trigger_count);
    printf("avg_save_time:%f\n",(double)ssd->save_time/ssd->save_sub_count);
    printf("update_sector:%ld\n",ssd->update_sector);
    printf("miss_req_count:%ld\n",ssd->ssd1_process_time_start);
    printf("SSD1_blocked_count:%f\n",(double)ssd->dram->SSD1_buffer->blocked_trigger_count);
	printf("SSD2_blocked_count:%f\n",(double)ssd->dram->SSD2_buffer->blocked_trigger_count);
	printf("SSD3_blocked_count:%f\n",(double)ssd->dram->SSD3_buffer->blocked_trigger_count);
	printf("SSD4_blocked_count:%f\n",(double)ssd->dram->SSD4_buffer->blocked_trigger_count);
	printf("SSD1_read_count:%f\n",(double)ssd->dram->SSD1_buffer->total_read_count);
	printf("SSD2_read_count:%f\n",(double)ssd->dram->SSD2_buffer->total_read_count);
	printf("SSD3_read_count:%f\n",(double)ssd->dram->SSD3_buffer->total_read_count);
	printf("SSD4_read_count:%f\n",(double)ssd->dram->SSD4_buffer->total_read_count);
	printf("SSD1_max_bloked:%f\n",(double)ssd->dram->SSD1_buffer->Max_Blocked_Count);
	printf("SSD2_max_bloked:%f\n",(double)ssd->dram->SSD2_buffer->Max_Blocked_Count);
	printf("SSD3_max_bloked:%f\n",(double)ssd->dram->SSD3_buffer->Max_Blocked_Count);
	printf("SSD4_max_bloked:%f\n",(double)ssd->dram->SSD4_buffer->Max_Blocked_Count);
	printf("SSD1_blocked_ave:%f\n",(double)ssd->dram->SSD1_buffer->total_blocked_count/ssd->dram->SSD1_buffer->blocked_trigger_count);
	printf("SSD2_blocked_ave:%f\n",(double)ssd->dram->SSD2_buffer->total_blocked_count/ssd->dram->SSD2_buffer->blocked_trigger_count);
	printf("SSD3_blocked_ave:%f\n",(double)ssd->dram->SSD3_buffer->total_blocked_count/ssd->dram->SSD3_buffer->blocked_trigger_count);
	printf("SSD4_blocked_ave:%f\n",(double)ssd->dram->SSD4_buffer->total_blocked_count/ssd->dram->SSD4_buffer->blocked_trigger_count);
	printf("SSD1_last_sub_count:%f\n",(double)ssd->dram->SSD1_buffer->Last_blocked_sub_count);
	printf("SSD2_last_sub_count:%f\n",(double)ssd->dram->SSD2_buffer->Last_blocked_sub_count);
	printf("SSD3_last_sub_count:%f\n",(double)ssd->dram->SSD3_buffer->Last_blocked_sub_count);
	printf("SSD4_last_sub_count:%f\n",(double)ssd->dram->SSD4_buffer->Last_blocked_sub_count);
	printf("SSD1_ave_time:%f\n",(double)ssd->dram->SSD1_buffer->total_time_service_sub/ssd->dram->SSD1_buffer->total_sub_count);
	printf("SSD2_ave_time:%f\n",(double)ssd->dram->SSD2_buffer->total_time_service_sub/ssd->dram->SSD2_buffer->total_sub_count);
	printf("SSD3_ave_time:%f\n",(double)ssd->dram->SSD3_buffer->total_time_service_sub/ssd->dram->SSD3_buffer->total_sub_count);
	printf("SSD4_ave_time:%f\n",(double)ssd->dram->SSD4_buffer->total_time_service_sub/ssd->dram->SSD4_buffer->total_sub_count);
	printf("FootPrint_count:%d\n",ssd->footPrint_count);
	printf("new_write_count:%d\n",ssd->new_page_count);
	statistic_output(ssd);  
	free_all_node(ssd);
	printf("\n");
	printf("the simulation is completed!\n");
	
	return 0;
}

/* Admit trace requests, dispatch subrequests and report completions in event order. */
struct ssd_info *simulate(struct ssd_info *ssd)
{
	int flag=1,flag1=0;
	double output_step=0;
	unsigned int a=0,b=0;

	printf("\n");
	printf("begin simulating.......................\n");
	printf("\n");
	printf("\n");
	printf("   ^o^    OK, please wait a moment, and enjoy music and coffee   ^o^    \n");

	ssd->tracefile = fopen(ssd->tracefilename,"r");
	if(ssd->tracefile == NULL)
	{  
		printf("the trace file can't open\n");
		return NULL;
	}

	fprintf(ssd->outputfile,"      arrive           lsn     size ope     begin time    response time    process time\n");	
	fflush(ssd->outputfile);

	while(flag!=100)      
	{
		flag=get_requests(ssd);
		if (flag == 0) {

            printf("new_write_length:%d\n",ssd->new_write_sub.queue_length);
			flag = 100;
			printf("end pre\n");
		}
		if(flag == 1)
		{
			if (ssd->parameter->dram_capacity!=0)
			{

				buffer_management(ssd);
//				distribute(ssd);
			} 
			else
			{
				no_buffer_distribute(ssd);
			}		
		}

		if(ssd->cpu_current_state == CPU_IDLE || (ssd->cpu_next_state == CPU_IDLE && ssd->cpu_next_state_predict_time >= ssd->current_time)){
			ssd->cpu_current_state = CPU_IDLE;

            process(ssd);

		}
		trace_output(ssd);
		if (flag == 0) {
			flag = 100;
			printf("end last\n");
		}
			
	}

	fclose(ssd->tracefile);
	return ssd;
}


int update_time(struct ssd_info *ssd)  
{  
	unsigned long long nearest_event_time;

	nearest_event_time=find_nearest_event(ssd);
	if (nearest_event_time==MAX_INT64)
	{
		ssd->current_time += 1;    
		return 0;
	}
	else
	{
		if(ssd->current_time == nearest_event_time)
			ssd->current_time += 1;  
		else
			ssd->current_time = nearest_event_time;
		
		return 1;
	}	
}

static unsigned long long queue_length(const struct sub_request *head)
{
    unsigned long long length = 0;
    for (const struct sub_request *sub = head; sub != NULL; sub = sub->next_node)
        ++length;
    return length;
}

unsigned long long get_req_num(struct ssd_info *ssd)
{
    unsigned long long count = 0;
    for (unsigned int i = 0; i < ssd->parameter->channel_number; ++i) {
        const struct channel_info *channel = &ssd->channel_head[i];
        count += queue_length(channel->subs_r_head);
        count += queue_length(channel->subs_w_head);
    }
    return count + queue_length(ssd->subs_w_head);
}

unsigned long long get_req_num_read(struct ssd_info *ssd)
{
    unsigned long long count = 0;
    for (unsigned int i = 0; i < ssd->parameter->channel_number; ++i)
        count += queue_length(ssd->channel_head[i].subs_r_head);
    return count;
}


unsigned int get_ppn_base_abs(struct ssd_info *ssd, int channel, int chip, int die, int plane, int block, int page){
	unsigned int page_plane=0,page_die=0,page_chip=0,page_channel=0;
	page_plane=ssd->parameter->page_block*ssd->parameter->block_plane; //number of page per plane
	page_die=page_plane*ssd->parameter->plane_die;                     //number of page per die
	page_chip=page_die*ssd->parameter->die_chip;                       //number of page per chip
	page_channel=page_chip*ssd->parameter->chip_channel[0];            //number of page per channel

	return page + ssd->parameter->page_block * block + page_plane * plane +\
			page_die * die + page_chip * chip + page_channel * channel;
}

struct sub_request *get_sub_request_for_recovery(struct ssd_info *ssd, int channel, int chip, int die, int plane, int block, int page){
	struct sub_request* sub = (struct sub_request*)malloc(sizeof(struct sub_request));                        /* Allocate a recovery subrequest. */
	alloc_assert(sub,"sub_request");
	memset(sub,0, sizeof(struct sub_request));
	struct local *location = (struct local*)malloc(sizeof(struct local));
	alloc_assert(sub,"struct local");
	memset(location,0, sizeof(struct local));

	unsigned int mask=0;
	if(ssd->parameter->subpage_page == 32){
		mask = 0xffffffff;
	}else{
		mask=~(0xffffffff<<(ssd->parameter->subpage_page));
	}
	
	location->channel = channel;
	location->chip = chip;
	location->die = die;
	location->plane = plane;
	location->block = block;
	location->page = page;
	
	sub->location = location;
	sub->lpn = ssd->stripe.checkLpn + 1;
	sub->size = size(mask);
	sub->ppn = get_ppn_base_abs(ssd, channel, chip, die, plane, block, page);
	sub->state=mask;
	sub->raidNUM = ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].page_head[page].raidID;

	sub->next_subs = ssd->raidReq->subs;
	ssd->raidReq->subs = sub;
	
	return sub;
}


void create_recovery_sub_read(struct ssd_info *ssd, int channel, int chip, int die, int plane, int block, int page){
	struct sub_request* sub = get_sub_request_for_recovery(ssd, channel, chip, die, plane, block, page);
		
	sub->begin_time = ssd->current_time;
	sub->current_state = SR_WAIT;
	sub->current_time=MAX_INT64;
	sub->next_state = SR_R_C_A_TRANSFER;
	sub->next_state_predict_time=MAX_INT64;
	
	sub->operation = READ;

	struct channel_info *p_ch = &ssd->channel_head[channel];
	if (p_ch->subs_r_tail!=NULL){
		p_ch->subs_r_tail->next_node=sub;
		p_ch->subs_r_tail=sub;
	}else{
		p_ch->subs_r_head=sub;
		p_ch->subs_r_tail=sub;
	}
	p_ch->read_queue_length++;
	
}

struct sub_request* create_recovery_sub_write(struct ssd_info *ssd, int channel, int chip, int die, int plane, int block, int page){
	unsigned int mask=0;
	struct sub_request* sub = get_sub_request_for_recovery(ssd, channel, chip, die, plane, block, page);

	if(ssd->parameter->subpage_page == 32){
		mask = 0xffffffff;
	}else{
		mask=~(0xffffffff<<(ssd->parameter->subpage_page));
	}
	sub->operation = WRITE;
	sub->current_state=SR_WAIT;
	sub->current_time=ssd->current_time;
	sub->begin_time = ssd->current_time;

	struct channel_info *p_ch = &ssd->channel_head[channel];
	if (p_ch->subs_w_tail!=NULL){
		p_ch->subs_w_tail->next_node=sub;
		p_ch->subs_w_tail=sub;
	}else{
		p_ch->subs_w_head=sub;
		p_ch->subs_w_tail=sub;
	}
	return sub;
}

void create_recovery_sub(struct ssd_info *ssd, int channel){
	for(int chipIndex = 0; chipIndex < ssd->parameter->chip_channel[0]; ++chipIndex){
		for(int dieIndex = 0; dieIndex < ssd->parameter->die_chip; ++dieIndex){
			for(int planeIndex = 0; planeIndex < ssd->parameter->plane_die; ++planeIndex){
				for(int blockIndex = 0; blockIndex < ssd->parameter->block_plane; ++blockIndex){
					for(int pageIndex = 0; pageIndex < ssd->parameter->page_block; ++pageIndex){
						long long raid = ssd->channel_head[channel].chip_head[chipIndex].die_head[dieIndex].plane_head[planeIndex].blk_head[blockIndex].page_head[pageIndex].raidID;
						if(raid != -1 && ssd->trip2Page[raid].using){
							int valid = ssd->channel_head[channel].chip_head[chipIndex].die_head[dieIndex].plane_head[planeIndex].blk_head[blockIndex].page_head[pageIndex].valid_state;
							ssd->needRecoveryAll++;
							if(valid == 0){
								ssd->needRecoveryInvalid++;
							}
							for(int i = 0; i < 3;i ++){
								int ppn = 0;
								if(ssd->trip2Page[raid].check[i] == VAIL_DRAID){
									ppn = ssd->dram->map->map_entry[ssd->trip2Page[raid].lpn[i]].pn;
								}else{
									abort();
								}
								struct local *location = find_location(ssd, ppn);
								alloc_assert(location, "create_recovery_sub");
								if(location->channel != channel){
									create_recovery_sub_read(ssd, location->channel, location->chip, location->die, location->plane, location->block, location->page);
								}else{
									create_recovery_sub_write(ssd, location->channel, location->chip, location->die, location->plane, location->block, location->page);
								}
								free(location);
							}
							struct local *location = ssd->trip2Page[raid].location;
							if(location->channel != channel){
								create_recovery_sub_read(ssd, location->channel, location->chip, location->die, location->plane, location->block, location->page);
							}else{
								create_recovery_sub_write(ssd, location->channel, location->chip, location->die, location->plane, location->block, location->page);
							}						
						}
					}
				}
			}
		}
	}
}


int get_recovery_max(struct ssd_info *ssd){
	int ret = 0;
	int pre = 0;
	long long allValid = 0;
	for(int channelIndex = 0; channelIndex < ssd->parameter->channel_number; channelIndex++){
		int now = 0;
		for(int chipIndex = 0; chipIndex < ssd->parameter->chip_channel[0]; ++chipIndex){
			for(int dieIndex = 0; dieIndex < ssd->parameter->die_chip; ++dieIndex){
				for(int planeIndex = 0; planeIndex < ssd->parameter->plane_die; ++planeIndex){
					for(int blockIndex = 0; blockIndex < ssd->parameter->block_plane; ++blockIndex){
						for(int pageIndex = 0; pageIndex < ssd->parameter->page_block; ++pageIndex){
							long long raid = ssd->channel_head[channelIndex].chip_head[chipIndex].die_head[dieIndex].plane_head[planeIndex].blk_head[blockIndex].page_head[pageIndex].raidID;
							if(raid != -1 && ssd->trip2Page[raid].using){
													
							}
							if(ssd->channel_head[channelIndex].chip_head[chipIndex].die_head[dieIndex].plane_head[planeIndex].blk_head[blockIndex].page_head[pageIndex].valid_state){
								allValid++;	
								now++;	
							}
						}
					}
				}
			}
		}

		printf("%d valid %d\n", channelIndex, now);
		
	}
	printf("all valid %lld\n", allValid);
	return ret;
}


struct ssd_info *simulate_for_recovery(struct ssd_info *ssd){
	while(1){
		if(!update_time(ssd)){
			if(get_req_num(ssd) == 0){
				int i = 0;
				for(; i < ssd->parameter->channel_number; ++i){
					if(ssd->channel_head[i].gc_command){
						break;
					}
				}
				if( i == ssd->parameter->channel_number){
					break;
				}
				
			}
		}
		if(ssd->cpu_current_state == CPU_IDLE || (ssd->cpu_next_state == CPU_IDLE && ssd->cpu_next_state_predict_time >= ssd->current_time)){
			ssd->cpu_current_state = CPU_IDLE;
			process(ssd);
		}
	}


	
	unsigned long long all = 0, entryCount = 0, exitCount = 0;

	long long i = 0;
	get_recovery_max(ssd);
	create_recovery_sub(ssd, 0);
	ssd->recoveryTime = ssd->current_time;
	//return  ssd;
	printf("shouled change %lld\n", get_req_num(ssd));
	//return ssd;
	while(get_req_num(ssd) > 0)      
	{
		update_time(ssd);
		if(++i % 1000 == 0){
			printf("i is %lld all %lld time %lld  read %lld\n", i,  get_req_num(ssd),ssd->current_time, get_req_num_read(ssd));
		}
		
		//if(ssd->cpu_current_state == CPU_IDLE || (ssd->cpu_next_state == CPU_IDLE && ssd->cpu_next_state_predict_time >= ssd->current_time)){
			ssd->cpu_current_state = CPU_IDLE;
			process(ssd);
		//}
		
		trace_output(ssd);
		
	}

	//fclose(ssd->tracefile);
	printf("all %lld entry %lld exit %lld\n", all, entryCount, exitCount);
	printf("%lld end clear.......................\n", ssd->current_time - ssd->recoveryTime);
	return ssd;
}


struct ssd_info *simulate_multiple(struct ssd_info *ssd, int sTIMES)
{
	int flag=1,flag1=0;
	double output_step=0;
	unsigned int a=0,b=0;
	//errno_t err;

	int simulate_times = 0;
	//int sTIMES = 10;
	printf("\n");
	printf("begin simulating.......................\n");
	printf("\n");
	printf("\n");
	printf("   ^o^    OK, please wait a moment, and enjoy music and coffee   ^o^    \n");
	fprintf(ssd->statisticfile, "requests            time       gc_count          r_lat          w_lat          w_lsb          w_csb          w_msb           f_gc       mov_page      free_lsb     r_req_count    w_req_count    same_pages       req_lsb       req_csb       req_msb       w_req_count_l    same_pages_l       req_lsb_l       req_csb_l       req_msb_l\n");
	while(simulate_times < sTIMES){
		ssd->tracefile = fopen(ssd->tracefilename,"r");
		if(ssd->tracefile == NULL){  
			printf("the trace file can't open\n");
			return NULL;
			}
		fseek(ssd->tracefile,0,SEEK_SET);
		printf("simulating %d times.\n", simulate_times);
		//printf("file point: %ld\n", ftell(ssd->tracefile));
		fprintf(ssd->outputfile,"      arrive           lsn     size ope     begin time    response time    process time\n");	
		fflush(ssd->outputfile);
		ssd->basic_time = ssd->current_time;
		flag = 1;

		while(flag!=100){
			flag=get_requests(ssd);
            if (flag == 0) {
                flag = 100;
                printf("end pre\n");
            }
			//trace_count++;
			if(flag == 1){   
				//printf("once\n");
				if (ssd->parameter->dram_capacity!=0){
					buffer_management(ssd);  
					distribute(ssd); 
					} 
				else{
					no_buffer_distribute(ssd);
					}		
				}
            ssd->cpu_current_state = CPU_IDLE;
            process(ssd);
			trace_output(ssd);

			if(flag == 0 && ssd->request_queue == NULL)
				flag = 100;
			if(ssd->completed_request_count > ((int)(ssd->total_request_num/10000))*10000*(simulate_times+1)){
				printf("It should be terminated.\n");
				flag = 100;
				}
			}
			
		fclose(ssd->tracefile);
		simulate_times++;
		
		unsigned int channel;
		}
	return ssd;
}

unsigned int  XOR_process(struct ssd_info * ssd, int size){
	unsigned addTime =  19000 / ssd->parameter->subpage_page * size;
	if(ssd->cpu_current_state == CPU_IDLE){
		ssd->cpu_current_state = CPU_BUSY;
		ssd->cpu_next_state = CPU_IDLE;
		ssd->cpu_next_state_predict_time = addTime + ssd->current_time;
	}else {
		ssd->cpu_next_state_predict_time +=  addTime;
	}
	return addTime;
}


/* Admit an arrived trace request. Return 1 on admission, -1 on deferral and 0 at EOF. */
int get_requests(struct ssd_info *ssd)  
{  
	char buffer[200];
	unsigned int lsn=0;
	int device,  size, ope,large_lsn, i = 0,j=0;
	int priority;
	struct request *request1;
	int flag = 1;
	long filepoint; 
	int64_t time_t = 0;
	int64_t nearest_event_time;    

	#ifdef DEBUG
	printf("enter get_requests,  current time:%lld\n",ssd->current_time);
	#endif

	if(feof(ssd->tracefile)) {
		return 0;
	}

	filepoint = ftell(ssd->tracefile);	
	fgets(buffer, 200, ssd->tracefile); 
	sscanf(buffer,"%lld %d %d %d %d %d",&time_t,&device,&lsn,&size,&ope,&priority);
	
	//printf("%lld\n", time_t);
    //=======================================
    priority = 1;   // Use a fixed priority for trace requests.
    if(ssd->firstTime_ == 0){
        ssd->firstTime_ = time_t;
    }
    if(time_t > 0){
        time_t -= ssd->firstTime_;
//        time_t = ssd->speed_up * time_t;
        time_t = ssd->basic_time + time_t;
    }else{
        time_t = ssd->current_time;
    }
	//=======================================
	if ((device<0)&&(lsn<0)&&(size<0)&&(ope<0))
	{
		return 100;
	}
	if(size==0){
		size = 1;
		}
	if (lsn<ssd->min_lsn) 
		ssd->min_lsn=lsn;
	if (lsn>ssd->max_lsn)
		ssd->max_lsn=lsn;
	/* Wrap host sector addresses into the data range below the reserved parity LPN. */
	if(ssd->parameter->allocation_scheme==0 && ssd->parameter->dynamic_allocation == 2)
        // Reserve one quarter of the stripe for parity.
		large_lsn=(int)((ssd->parameter->subpage_page*ssd->parameter->page_block*ssd->parameter->block_plane*ssd->parameter->plane_die*ssd->parameter->die_chip*(ssd->parameter->chip_num))*(1-ssd->parameter->overprovide)*0.75);
	else
		large_lsn=(int)((ssd->parameter->subpage_page*ssd->parameter->page_block*ssd->parameter->block_plane*ssd->parameter->plane_die*ssd->parameter->die_chip*ssd->parameter->chip_num)*(1-ssd->parameter->overprovide));
	large_lsn = ssd->stripe.checkStart - 1;
	large_lsn *= ssd->parameter->subpage_page;
	lsn = lsn%large_lsn;

	nearest_event_time=find_nearest_event(ssd);
	if (nearest_event_time==MAX_INT64)
	{
		ssd->current_time=time_t;
	}
	else
	{   
		if(nearest_event_time<time_t)
		{
			/* Replay this trace entry after processing the earlier device event. */
			fseek(ssd->tracefile,filepoint,0); 
			if(ssd->current_time<=nearest_event_time)
				ssd->current_time=nearest_event_time;
			return -1;
		}
		else
		{
			if (ssd->request_queue_length>=ssd->parameter->queue_length)
			{
				fseek(ssd->tracefile,filepoint,0);
				ssd->current_time=nearest_event_time;
				return -1;
			} 
			else
			{
				ssd->current_time=time_t;
			}
		}
	}

	if(time_t < 0)
	{
		printf("error!\n");
		while(1){}
	}

	if(feof(ssd->tracefile))
	{

		return 0;
	}

	request1 = (struct request*)malloc(sizeof(struct request));
	alloc_assert(request1,"request");
	memset(request1,0, sizeof(struct request));

	request1->completeFlag = 0;
	request1->all = 0;
	request1->now = 0;
	request1->time = time_t;
	request1->lsn = lsn;
	request1->size = size;
	request1->operation = ope;	
	request1->priority = priority;
	request1->begin_time = time_t;
	request1->response_time = 0;	
	request1->energy_consumption = 0;	
	request1->next_node = NULL;
	request1->distri_flag = 0;              // indicate whether this request has been distributed already
	request1->subs = NULL;
	request1->need_distr_flag = NULL;
	request1->complete_lsn_count=0;         //record the count of lsn served by buffer
	request1->MergeFlag = 0;
    request1->patch_req_response_time = 0;
    request1->now_sub_count = 0;
    request1->processed_flag = 0;
    request1->backup_sub_count = 0;
    request1->backup_sub_total_count = 0;
    request1->last_sub_complete_time = 0;
    request1->backup_write_flag = 0;
	filepoint = ftell(ssd->tracefile);		// set the file point
	ssd->counttmp1++;

	ssd->preRequestArriveTime[ssd->preRequestArriveTimeIndex] = time_t;
	ssd->preRequestArriveTimeIndex = (ssd->preRequestArriveTimeIndex + 1) % ssd->preRequestArriveTimeIndexMAX;
	//request1->operation = WRITE;



	// Append the new request to the SSD request queue.
	if(ssd->request_queue == NULL)          //The queue is empty
	{
		ssd->request_queue = request1;
		ssd->request_tail = request1;
		ssd->request_queue_length++;
	}
	else
	{			
		(ssd->request_tail)->next_node = request1;	
		ssd->request_tail = request1;			
		ssd->request_queue_length++;
	}

	if(ssd->request_queue_length > ssd->max_queue_depth){
		ssd->max_queue_depth = ssd->request_queue_length;
		}

	struct request *pre_req = ssd->request_queue;
	int read_count = 0;
	int write_count = 0;
	int empty_req = 0;
	while(pre_req != NULL){
		if(pre_req->subs == 0){
			empty_req++;
		}
		if(pre_req->operation == READ){
			read_count++;
		}else{
			write_count++;
		}
		pre_req = pre_req->next_node;
	}

	if (request1->operation==1)             // Trace operations use 1 for reads and 0 for writes.
	{
		ssd->ave_read_size=(ssd->ave_read_size*ssd->read_request_count+request1->size)/(ssd->read_request_count+1);
	} 
	else
	{
		ssd->ave_write_size=(ssd->ave_write_size*ssd->write_request_count+request1->size)/(ssd->write_request_count+1);
	}

	
	filepoint = ftell(ssd->tracefile);	
	fgets(buffer, 200, ssd->tracefile);    // Peek at the next trace record to obtain its arrival time.
	sscanf(buffer,"%lld %d %d %d %d",&time_t,&device,&lsn,&size,&ope);
	ssd->next_request_time=time_t;
	fseek(ssd->tracefile,filepoint,0);
	
	return 1;
}

void create_raid_patch(struct ssd_info *ssd,struct request* new_request,int lpn,int last_lpn,int create_flag){
    int lpn_count = 0;
    if(create_flag == 0){
        ssd->preSubWriteNowPos++;
    }
    lpn_count = ssd->preSubWriteNowPos;
//    if(lpn == last_lpn){
    if(ssd->preSubWriteNowPos != 0){    // Process the accumulated writes.
        ssd->preSubWriteNowPos = 0;
        ssd->patch_complete = 1;
    }
//    }
    if(ssd->patch_complete)   // The current batch is ready for processing.
    {
        for(int i = 0;i < lpn_count;i++)
        { // Skip empty slots in the pending LPN array.
            if(ssd->PreWriteSub[i].stripe == -1)  // Skip writes already processed for this batch.
            {
                continue;
            }
            create_parity(ssd, new_request, ssd->PreWriteSub[i].stripe,lpn_count);
        }
    }
}


/* Serve buffered read hits directly. For writes, update LRU order and write back evicted data. */
struct ssd_info * buffer_management(struct ssd_info *ssd)
{
	unsigned int j,lsn,lpn,last_lpn,first_lpn,index,complete_flag=0, state,full_page;
	unsigned int flag=0,need_distb_flag,lsn_flag,flag1=1,active_region_flag=0;           
	struct request *new_request;
	struct buffer_group *buffer_node,key;
	unsigned int mask=0,offset1=0,offset2=0;
    struct sub_request *insert_sub;
    unsigned int insert_sub_state=0, insert_sub_size=0,insert_sub_lpn=0;
    int channel=-1;
    int new_write_flag = 0;

	#ifdef DEBUG
	printf("enter buffer_management,  current time:%lld\n",ssd->current_time);
	#endif
	ssd->dram->current_time=ssd->current_time;
	full_page=~(0xffffffff<<ssd->parameter->subpage_page);
	
	new_request=ssd->request_tail;
	lsn=new_request->lsn;   // The trace supplies a logical sector address.
	lpn=new_request->lsn/ssd->parameter->subpage_page;  // Convert the starting sector address to a logical page number.
	last_lpn=(new_request->lsn+new_request->size-1)/ssd->parameter->subpage_page;
	first_lpn=new_request->lsn/ssd->parameter->subpage_page;
    
	new_request->need_distr_flag=(unsigned int*)malloc(sizeof(unsigned int)*((last_lpn-first_lpn+1)*ssd->parameter->subpage_page/32+1));
	alloc_assert(new_request->need_distr_flag,"new_request->need_distr_flag");
	memset(new_request->need_distr_flag, 0, sizeof(unsigned int)*((last_lpn-first_lpn+1)*ssd->parameter->subpage_page/32+1));
	
	if(new_request->operation==READ) 
	{
// Visit the logical pages covered by the request.
		while(lpn<=last_lpn)      		
		{
			unsigned char readBufHit = 0;
			unsigned int readBitMAp = 0;
			unsigned int readHitMAp = 0;
            struct local *location = NULL;
            int read_sub_channel = -1;
			need_distb_flag=full_page;   
			key.group=lpn;
			//buffer_node= (struct buffer_group*)avlTreeFind(ssd->dram->buffer, (TREE_NODE *)&key);		// buffer node 
			location = find_location(ssd,ssd->dram->map->map_entry[lpn].pn);
// Use the physical channel to identify the member SSD.
            read_sub_channel = location->channel;
			read_sub_channel = read_sub_channel % 4;
            switch(read_sub_channel){
                case 0:
					ssd->dram->SSD1_buffer->total_read_count++;
                    buffer_node= (struct buffer_group*)hash_find(ssd,ssd->dram->SSD1_buffer, (HASH_NODE *)&key,ssd->page2Trip[lpn],NULL);
                    break;
                case 1:
					ssd->dram->SSD2_buffer->total_read_count++;
                    buffer_node= (struct buffer_group*)hash_find(ssd,ssd->dram->SSD2_buffer, (HASH_NODE *)&key,ssd->page2Trip[lpn],NULL);
                    break;
                case 2:
					ssd->dram->SSD3_buffer->total_read_count++;
                    buffer_node= (struct buffer_group*)hash_find(ssd,ssd->dram->SSD3_buffer, (HASH_NODE *)&key,ssd->page2Trip[lpn],NULL);
                    break;
                case 3:
					ssd->dram->SSD4_buffer->total_read_count++;
                    buffer_node= (struct buffer_group*)hash_find(ssd,ssd->dram->SSD4_buffer, (HASH_NODE *)&key,ssd->page2Trip[lpn],NULL);
                    break;
                default:
                    printf("read Error!\n");
                    abort();
            }

//			buffer_node= (struct buffer_group*)hash_find(ssd,ssd->dram->buffer, (HASH_NODE *)&key,ssd->page2Trip[lpn],NULL);
// Check the requested sectors within this cached page.
			while((buffer_node!=NULL)&&(lsn<(lpn+1)*ssd->parameter->subpage_page)&&(lsn<=(new_request->lsn+new_request->size-1)))             			
			{
				lsn_flag=full_page;
				mask=1 << (lsn%ssd->parameter->subpage_page);
				readBitMAp |= mask;
				if(mask> (1 <<31))
				{
					printf("the subpage number is larger than 32!add some cases");
					getchar(); 		   
				}
				else if((buffer_node->stored & mask)==mask) //Check the buffer node validity
				{
					flag=1;
					lsn_flag=lsn_flag&(~mask);
				}

				if(flag==1)
				{
                    switch(read_sub_channel) {
                        case 0:
                            if(ssd->dram->SSD1_buffer->buffer_head!=buffer_node)    // move the hit one to head
                            {
                                //delete the origin one
                                if(ssd->dram->SSD1_buffer->buffer_tail==buffer_node)
                                {
                                    buffer_node->LRU_link_pre->LRU_link_next=NULL;
                                    ssd->dram->SSD1_buffer->buffer_tail=buffer_node->LRU_link_pre;
                                }
                                else
                                {
                                    buffer_node->LRU_link_pre->LRU_link_next=buffer_node->LRU_link_next;
                                    buffer_node->LRU_link_next->LRU_link_pre=buffer_node->LRU_link_pre;
                                }
                                //insert to head
                                buffer_node->LRU_link_next=ssd->dram->SSD1_buffer->buffer_head;
                                ssd->dram->SSD1_buffer->buffer_head->LRU_link_pre=buffer_node;
                                buffer_node->LRU_link_pre=NULL;
                                ssd->dram->SSD1_buffer->buffer_head=buffer_node;
                            }
                            break;
                        case 1:
                            if(ssd->dram->SSD2_buffer->buffer_head!=buffer_node)
                            {
                                if(ssd->dram->SSD2_buffer->buffer_tail==buffer_node)
                                {
                                    buffer_node->LRU_link_pre->LRU_link_next=NULL;
                                    ssd->dram->SSD2_buffer->buffer_tail=buffer_node->LRU_link_pre;
                                }
                                else
                                {
                                    buffer_node->LRU_link_pre->LRU_link_next=buffer_node->LRU_link_next;
                                    buffer_node->LRU_link_next->LRU_link_pre=buffer_node->LRU_link_pre;
                                }
                                buffer_node->LRU_link_next=ssd->dram->SSD2_buffer->buffer_head;
                                ssd->dram->SSD2_buffer->buffer_head->LRU_link_pre=buffer_node;
                                buffer_node->LRU_link_pre=NULL;
                                ssd->dram->SSD2_buffer->buffer_head=buffer_node;
                            }
                            break;
                        case 2:
                            if(ssd->dram->SSD3_buffer->buffer_head!=buffer_node)
                            {
                                if(ssd->dram->SSD3_buffer->buffer_tail==buffer_node)
                                {
                                    buffer_node->LRU_link_pre->LRU_link_next=NULL;
                                    ssd->dram->SSD3_buffer->buffer_tail=buffer_node->LRU_link_pre;
                                }
                                else
                                {
                                    buffer_node->LRU_link_pre->LRU_link_next=buffer_node->LRU_link_next;
                                    buffer_node->LRU_link_next->LRU_link_pre=buffer_node->LRU_link_pre;
                                }
                                buffer_node->LRU_link_next=ssd->dram->SSD3_buffer->buffer_head;
                                ssd->dram->SSD3_buffer->buffer_head->LRU_link_pre=buffer_node;
                                buffer_node->LRU_link_pre=NULL;
                                ssd->dram->SSD3_buffer->buffer_head=buffer_node;
                            }
                            break;
                        case 3:
                            if(ssd->dram->SSD4_buffer->buffer_head!=buffer_node)
                            {
                                if(ssd->dram->SSD4_buffer->buffer_tail==buffer_node)
                                {
                                    buffer_node->LRU_link_pre->LRU_link_next=NULL;
                                    ssd->dram->SSD4_buffer->buffer_tail=buffer_node->LRU_link_pre;
                                }
                                else
                                {
                                    buffer_node->LRU_link_pre->LRU_link_next=buffer_node->LRU_link_next;
                                    buffer_node->LRU_link_next->LRU_link_pre=buffer_node->LRU_link_pre;
                                }
                                buffer_node->LRU_link_next=ssd->dram->SSD4_buffer->buffer_head;
                                ssd->dram->SSD4_buffer->buffer_head->LRU_link_pre=buffer_node;
                                buffer_node->LRU_link_pre=NULL;
                                ssd->dram->SSD4_buffer->buffer_head=buffer_node;
                            }
                            break;
                        default:
                            printf("channel do not match!");
                            break;
                    }
					// update the bitmap
					readHitMAp |= mask;
					readBufHit = 1;
					
//					ssd->dram->buffer->read_hit++;
					new_request->complete_lsn_count++;											
				}		
				else if(flag==0){
//						ssd->dram->buffer->read_miss_hit++;
				}
				need_distb_flag=need_distb_flag&lsn_flag;
				
				flag=0;		
				lsn++;
		
			}
            // handle the missing
			while((buffer_node == NULL)&&(lsn<(lpn+1)*ssd->parameter->subpage_page)&&(lsn<=(new_request->lsn+new_request->size-1))){
				mask=1 << (lsn%ssd->parameter->subpage_page);
				readBitMAp |= mask;
				lsn++;
//				ssd->dram->buffer->read_miss_hit++;
			}
            // when missing, create the sub_req to read from flash
			if(need_distb_flag){
				new_request->all++;
				new_request->now++;
				struct sub_request *sub = creat_sub_request(ssd,lpn,size(need_distb_flag), need_distb_flag,new_request,new_request->operation,0, ssd->page2Trip[lpn]);
				ssd->channel_head[sub->location->channel].read_num++;
			}

			if(readBufHit == 1){	
				ssd->dram->buffer->read_hit++;
				readBufHit = 0;
			}else{
				ssd->dram->buffer->read_miss_hit++;
			}
			
			index=(lpn-first_lpn)/(32/ssd->parameter->subpage_page); 			
			new_request->need_distr_flag[index]=new_request->need_distr_flag[index]|(need_distb_flag<<(((lpn-first_lpn)%(32/ssd->parameter->subpage_page))*ssd->parameter->subpage_page));	
			lpn++;
			
		}
	}  
	else if(new_request->operation==WRITE)
    {
        new_request->temp_time = 0;
        new_request->new_write_flag = 0;
        new_request->pre_complete_time = 0;
        // Visit each page covered by the write.
		while(lpn<=last_lpn)           	
		{
            // record lpn been read
			if(ssd->footPrint_page[lpn] == 0){
				ssd->footPrint_page[lpn] = 1;
				ssd->footPrint_count++;
			}
			need_distb_flag=full_page;
			mask=~(0xffffffff<<(ssd->parameter->subpage_page));
			state=mask;
            // Mask off sectors outside the request on its first and last pages.
			if(lpn==first_lpn)
			{
				offset1=ssd->parameter->subpage_page-((lpn+1)*ssd->parameter->subpage_page-new_request->lsn);
				state=state&(0xffffffff<<offset1);
			}
			if(lpn==last_lpn)
			{
				offset2=ssd->parameter->subpage_page-((lpn+1)*ssd->parameter->subpage_page-(new_request->lsn+new_request->size));
				state=state&(~(0xffffffff<<offset2));
			}
            // Create a RAID write for a newly mapped page when stripe placement is enabled.
            if(ssd->dram->map->map_entry[lpn].state == 0 && ssd->parameter->allocation_scheme==0 && ssd->parameter->dynamic_allocation == 2 && ssd->page2Trip[lpn] == 0)
            {
                new_write_flag = 1;
                creat_sub_write_request_for_raid(ssd,lpn, state, new_request, ~(0xffffffff<<(ssd->parameter->subpage_page)));
				ssd->new_page_count++;
            }else{  // Merge writes and track pending stripe updates.
                int sub_ssd = -1;
                int Merge_flag = 0;
                int lpn_count;

                for(int i = 0;i < ssd->preSubWriteNowPos;i++)   // Search the pending writes for the same logical page.
                {
                    if(lpn == ssd->PreWriteSub[i].lpn)   // Merge writes to the same LPN.
                    {
                        Merge_flag = 1;
                        ssd->PreWriteSub[i].state |= state;
                        ssd->PreWriteSub[i].sub_size = size(ssd->PreWriteSub[i].state);
                        break;
                    }
                }

                if(Merge_flag == 0 && lpn != ssd->stripe.checkLpn)  // Stage an unmerged data-page write.
                {
                    int full = 0;
                    for (int i = 0; i < ssd->PreWriteSubLenth; i++) // Keep this write until the stripe's parity update can be issued.
                    {
                        if (ssd->PreWriteSub[i].stripe == -1)
                        {
                            ssd->PreWriteSub[i].lpn = lpn;
                            ssd->PreWriteSub[i].sub_size = size(state);
                            ssd->PreWriteSub[i].state = state;
                            ssd->PreWriteSub[i].stripe = ssd->page2Trip[lpn];
                            full = 1;
                            break;
                        }
                    }
                    if (full == 0)
                    {
                        printf("数组溢满\n");
                    }
                    // Track data-page changes for the parity update.
                    if (lpn != ssd->stripe.checkLpn)
                    {
                        int raidID = ssd->page2Trip[lpn];
                        ssd->preSubWriteLpn[ssd->preSubWriteNowPos] = lpn + 1; // Store LPN plus one so zero continues to identify a free slot.
                        for (int i = 0; i < ssd->stripe.all - 1; ++i)
                        {
                            if (ssd->trip2Page[raidID].lpn[i] == lpn)
                            {
                                ssd->trip2Page[raidID].changeQueuePos[i] = ssd->preSubWriteNowPos + 1; // Store LPN plus one so zero continues to identify a free slot.
                                break;
                            }
                        }
                        create_raid_patch(ssd,new_request,lpn,last_lpn,0);
                    }
                }
            }
			lpn++;
		}
	}
	complete_flag = 1;
	for(j=0;j<=(last_lpn-first_lpn+1)*ssd->parameter->subpage_page/32;j++)
	{
		if(new_request->need_distr_flag[j] != 0)
		{
			complete_flag = 0;
		}
	}
    // Account for the buffered write's timing.
    if(new_request->operation == WRITE && new_request->all >= 1){
        ssd->ssd1_process_time_start++;
		new_request->pre_complete_time = ssd->current_time + 1000;
    }
    if((complete_flag == 1) && (new_request->subs == NULL) && (new_request->all == 0)) {
        if (new_request->operation == WRITE) {
            new_request->begin_time = ssd->current_time;
            new_request->response_time = ssd->current_time + 1000;
        }
    }

	return ssd;
}

/* Look up the physical page containing this logical sector. */
unsigned int lpn2ppn(struct ssd_info *ssd,unsigned int lsn)
{
	int lpn, ppn;	
	struct entry *p_map = ssd->dram->map->map_entry;                // Use the in-memory page mapping table.
#ifdef DEBUG
	printf("enter lpn2ppn,  current time:%lld\n",ssd->current_time);
#endif
	lpn = lsn/ssd->parameter->subpage_page;			// Convert sectors to pages using the configured sectors per page.
	ppn = (p_map[lpn]).pn;                     // Read the mapped physical page number.
	return ppn;
}

/* Issue flash reads for sectors the buffer could not serve. */
struct ssd_info *distribute(struct ssd_info *ssd)
{
	unsigned int start, end, first_lsn,last_lsn,lpn,flag=0,flag_attached=0,full_page;
	unsigned int j, k, sub_size;
	int i=0;
	struct request *req;
	struct sub_request *sub;
	unsigned int* complt;
	return ssd;
	#ifdef DEBUG
	printf("enter distribute,  current time:%lld\n",ssd->current_time);
	#endif
	full_page=~(0xffffffff<<ssd->parameter->subpage_page);

	req = ssd->request_tail;
	if(req->response_time != 0){
		return ssd;
	}
	if (req->operation==WRITE)
	{
		return ssd;
	}

	if(req != NULL)
	{
		
		if(req->distri_flag == 0)
		{
			if(req->complete_lsn_count != ssd->request_tail->size)
			{		
				first_lsn = req->lsn;				
				last_lsn = first_lsn + req->size;
				complt = req->need_distr_flag;
				start = first_lsn - first_lsn % ssd->parameter->subpage_page;
				end = (last_lsn/ssd->parameter->subpage_page + 1) * ssd->parameter->subpage_page;
				i = (end - start - 1)/32;	// ?

				while(i >= 0)
				{
					for(j=0; j<32/ssd->parameter->subpage_page; j++)
					{	
						k = (complt[((end-start - 1)/32-i)] >>(ssd->parameter->subpage_page*j)) & full_page;	
						ssd->read2++;
						if (k !=0)
						{
							
							lpn = start/ssd->parameter->subpage_page+ ((end-start - 1)/32-i)*32/ssd->parameter->subpage_page + j;
							sub_size=transfer_size(ssd,k,lpn,req);
							
							if (sub_size==0) 
							{
								continue;
							}
							else
							{	
								ssd->read4++;
								sub=creat_sub_request(ssd,lpn,sub_size,0,req,req->operation,0, ssd->page2Trip[lpn]);
								if(sub_size != ssd->parameter->subpage_page)
									sub->readXorFlag = 1;
							}	
						}
					}
					i = i-1;
				}

			}
			else if(req->subs == NULL)
			{
				req->begin_time=ssd->current_time;
				req->response_time=ssd->current_time+1000;   
			}

		}
	}
	return ssd;
}

void delete_req_help_read(struct ssd_info *ssd, struct sub_request *tmp){
	struct sub_request *p = NULL;
	struct sub_request *sub = ssd->channel_head[tmp->location->channel].subs_r_head;
	int i = tmp->location->channel;
	while(sub){
		if(sub == tmp){
			if(sub!=ssd->channel_head[i].subs_r_head){		
				p->next_node=sub->next_node;
				if(sub == ssd->channel_head[i].subs_r_tail){
					ssd->channel_head[i].subs_r_tail = p;
				}
			}			
			else{	
				if (ssd->channel_head[i].subs_r_head!=ssd->channel_head[i].subs_r_tail){
					ssd->channel_head[i].subs_r_head=sub->next_node;
				}else{
					ssd->channel_head[i].subs_r_head=NULL;
					ssd->channel_head[i].subs_r_tail=NULL;
				}							
			}
            ssd->channel_head[i].read_queue_length--;
			return;
		}
		p = sub;
		sub = sub->next_node;
	}

}

void delete_req(struct ssd_info *ssd ,struct request **pre_node, struct request **req){
	struct sub_request *tmp;
	while((*req)->subs!=NULL)
	{
		tmp = (*req)->subs;
		if(tmp->operation == READ){
			delete_req_help_read(ssd , tmp);
		}
		(*req)->subs = tmp->next_subs;
		if (tmp->update!=NULL)
		{
			delete_req_help_read(ssd , tmp->update);
			free(tmp->update->location);
			tmp->update->location=NULL;
			free(tmp->update);
			tmp->update=NULL;
		}
		free(tmp->location);
		tmp->location=NULL;
		free(tmp);
		tmp=NULL;
	}
				
	if( (*pre_node) == NULL)
	{
		if((*req)->next_node == NULL)
		{
			free((*req)->need_distr_flag);
			(*req)->need_distr_flag=NULL;
			free((*req));
			(*req) = NULL;
			ssd->request_queue = NULL;
			ssd->request_tail = NULL;
			ssd->request_queue_length--;
		}
		else
		{
			ssd->request_queue = (*req)->next_node;
			(*pre_node) = (*req);
			(*req) = (*req)->next_node;
			free((*pre_node)->need_distr_flag);
			(*pre_node)->need_distr_flag=NULL;
			free((*pre_node));
			(*pre_node) = NULL;
			ssd->request_queue_length--;
		}
	}
	else
	{
		if((*req)->next_node == NULL)
		{
			(*pre_node)->next_node = NULL;
			free((*req)->need_distr_flag);
			(*req)->need_distr_flag=NULL;
			free((*req));
			(*req) = NULL;
			ssd->request_tail = (*pre_node);	
			ssd->request_queue_length--;
		}
		else
		{
			(*pre_node)->next_node = (*req)->next_node;
			free((*req)->need_distr_flag);
			(*req)->need_distr_flag=NULL;
			free((*req));
            (*req) = NULL;
			(*req) = (*pre_node)->next_node;
			ssd->request_queue_length--;
		}

	}
}

/* Retire completed requests after processing their subrequests and record completion
 * statistics. */
void trace_output(struct ssd_info* ssd){
	int flag = 1;	
	int64_t start_time, end_time,patch_end_time;
	struct request *req, *pre_node;
	struct sub_request *sub, *tmp;

	unsigned int full_page;

#ifdef DEBUG
	printf("enter trace_output,  current time:%lld\n",ssd->current_time);
#endif
	int debug_0918 = 0;
	pre_node=NULL;
	req = ssd->request_queue;
	start_time = 0;
	end_time = 0;
    patch_end_time = 0;

	if(req == NULL)
		return;
	if(ssd->parameter->subpage_page == 32){
		full_page = 0xffffffff;
	}
	else{
		full_page=~(0xffffffff<<(ssd->parameter->subpage_page));
	}
	
	struct sub_request *preCacheNode = NULL;
	req = ssd->raidReq;
	sub = req->subs;
	while(sub){
		if((sub->current_state == SR_COMPLETE)||((sub->next_state==SR_COMPLETE)&&(sub->next_state_predict_time<=ssd->current_time))){
			if(!preCacheNode){
				req->subs = sub->next_subs;
				free(sub->location);
				free(sub);
				sub = req->subs;
			}else {
				preCacheNode->next_subs = sub->next_subs;
				free(sub->location);
				free(sub);
				sub = preCacheNode->next_subs;
			}
		}else{	
			preCacheNode = sub;
			sub = sub->next_subs;
		}
	}
	
	req = ssd->request_queue;
	sub = req->subs;
	while(req != NULL)	
	{
		sub = req->subs;
		flag = 1;
		start_time = 0;
		end_time = 0;
        patch_end_time = 0;

		if(req->response_time != 0)
		{
			fprintf(ssd->outputfile,"%16lld %10d %6d %2d %16lld %16lld %10lld\n",req->time,req->lsn, req->size, req->operation, req->begin_time, req->response_time, req->response_time-req->time);
			fflush(ssd->outputfile);
			ssd->completed_request_count++;
			if(ssd->completed_request_count%10000 == 0){
				printf("completed requests: %ld\n", ssd->completed_request_count);
				//statistic_output_easy(ssd, ssd->completed_request_count);
				ssd->newest_read_avg = 0;
				ssd->newest_write_avg = 0;
				ssd->newest_read_request_count = 0;
				ssd->newest_write_request_count = 0;
				ssd->newest_write_lsb_count = 0;
				ssd->newest_write_csb_count = 0;
				ssd->newest_write_msb_count = 0;
				ssd->newest_write_request_completed_with_same_type_pages = 0;
				//***************************************************************************
				int channel;
				int this_day;
				this_day = (int)(ssd->current_time/1000000000/3600/24);

				if(this_day>ssd->time_day){
					printf("Day %d begin......\n", this_day);
					ssd->time_day = this_day;
					if((ssd->parameter->dr_switch==1)&&(this_day%ssd->parameter->dr_cycle==0)){
						for(channel=0;channel<ssd->parameter->channel_number;channel++){
							dr_for_channel(ssd, channel);
							}
						}
                }
				//***************************************************************************
            }
			
			if(debug_0918){
				printf("complet"
                       ""
                       "ed requests: %ld\n", ssd->completed_request_count);
				}
			
			if(req->response_time-req->begin_time==0)
			{
				printf("the response time is 0?? \n");
				getchar();
			}

			if (req->operation==READ)
			{
				ssd->read_request_count++;
				ssd->read_avg=ssd->read_avg+(req->response_time-req->time);
				//===========================================
				ssd->newest_read_request_count++;
				ssd->newest_read_avg = ssd->newest_read_avg+(end_time-req->time);
				//===========================================
			} 
			else
			{
                if(req->new_write_flag == 1){
                    ssd->new_write_time += (req->response_time - req->temp_time);
                    ssd->new_write_count++;
                }else{
                    ssd->update_write_time += (req->response_time - req->temp_time);
                    ssd->update_write_count++;
                }
				ssd->write_request_count++;
				ssd->write_avg=ssd->write_avg+(req->response_time-req->time);
//				fprintf(ssd->statisticfile,"req_response_time:%d\n",req->response_time-req->time);
				//===========================================
				ssd->newest_write_request_count++;
				ssd->newest_write_avg = ssd->newest_write_avg+(end_time-req->time);
				ssd->last_write_lat = end_time-req->time;
				//--------------------------------------------
                // Accumulate write response time for the batch.
                ssd->write_response_time=ssd->write_response_time+(req->patch_req_response_time-req->time);
                //=================================================
				int new_flag = 1;
				int origin;
				struct sub_request *next_sub_a;
				next_sub_a = req->subs;
			}

			if(pre_node == NULL)
			{
				if(req->next_node == NULL)
				{
					free(req->need_distr_flag);
					req->need_distr_flag=NULL;
					free(req);
					req = NULL;
					ssd->request_queue = NULL;
					ssd->request_tail = NULL;
					ssd->request_queue_length--;
				}
				else
				{
					ssd->request_queue = req->next_node;
					pre_node = req;
					req = req->next_node;
					free(pre_node->need_distr_flag);
					pre_node->need_distr_flag=NULL;
					free((void *)pre_node);
					pre_node = NULL;
					ssd->request_queue_length--;
				}
			}
			else
			{
				if(req->next_node == NULL)
				{
					pre_node->next_node = NULL;
					free(req->need_distr_flag);
					req->need_distr_flag=NULL;
					free(req);
					req = NULL;
					ssd->request_tail = pre_node;
					ssd->request_queue_length--;
				}
				else
				{
					pre_node->next_node = req->next_node;
					free(req->need_distr_flag);
					req->need_distr_flag=NULL;
					free((void *)req);
					req = pre_node->next_node;
					ssd->request_queue_length--;
				}
			}
		}
		else
		{
			flag=0;
			while(sub != NULL)
			{
                struct sub_request *temp = NULL;
				if(start_time == 0)
					start_time = sub->begin_time;
				if(start_time > sub->begin_time)
					start_time = sub->begin_time;
				if(end_time < sub->complete_time)
					end_time = sub->complete_time;
                //=========================================
				if((sub->current_state == SR_COMPLETE)||((sub->next_state==SR_COMPLETE)&&(sub->next_state_predict_time<=ssd->current_time)))	// if any sub-request is not completed, the request is not completed
				{
                    temp  = sub->next_subs;
                    if(sub->req != NULL && sub->complete_time < sub->req->last_sub_complete_time){
                        struct local* sub_local = sub->location;
                        sub->req->all++;
                        sub->req->now++;
                        del_sub_from_request(ssd,sub->req,sub);
                        free(sub_local);
                        free(sub);
                        sub = NULL;
                    }
					flag = 1;
					sub = temp;
				}
				else
				{
					flag=0;
					break;
				}
			}
			if((flag == 0) && (req->subs == NULL)){
				flag = 1;
			}
			if(flag == 1 && req->completeFlag == 0)
			{
				if(req->subs == NULL){
					start_time = req->time;
					end_time = start_time + 1000;
				}

				req->completeFlag = 1;
				//fprintf(ssd->outputfile,"%10I64u %10u %6u %2u %16I64u %16I64u %10I64u\n",req->time,req->lsn, req->size, req->operation, start_time, end_time, end_time-req->time);
				fprintf(ssd->outputfile,"%16lld %10d %6d %2d %16lld %16lld %10lld",req->time,req->lsn, req->size, req->operation, start_time, end_time, end_time-req->time);
				fprintf(ssd->outputfile," %lu %u %u %u\n",ssd->direct_erase_count + ssd->normal_erase, 0, 0,ssd->moved_page_count);
				fflush(ssd->outputfile);
				ssd->completed_request_count++;
				if(ssd->completed_request_count%10000 == 0){
					printf("completed requests: %ld, max_queue_depth: %d, ", ssd->completed_request_count, ssd->max_queue_depth);
					printf("free_lsb: %ld, free_csb: %ld, free_msb: %ld\n", ssd->free_lsb_count, ssd->free_csb_count, ssd->free_msb_count);
					ssd->max_queue_depth = 0;
					statistic_output_easy(ssd, ssd->completed_request_count);
					ssd->newest_read_avg = 0;
					ssd->newest_write_avg = 0;
					ssd->newest_write_avg_l = 0;
					ssd->newest_read_request_count = 0;
					ssd->newest_write_request_count = 0;
					ssd->newest_write_lsb_count = 0;
					ssd->newest_write_csb_count = 0;
					ssd->newest_write_msb_count = 0;
					ssd->newest_write_request_completed_with_same_type_pages_l = 0;
					ssd->newest_write_request_num_l= 0;
					ssd->newest_req_with_lsb_l = 0;
					ssd->newest_req_with_csb_l = 0;
					ssd->newest_req_with_msb_l = 0;
					ssd->newest_write_request_completed_with_same_type_pages = 0;
					ssd->newest_req_with_lsb = 0;
					ssd->newest_req_with_csb = 0;
					ssd->newest_req_with_msb = 0;
					//***************************************************************************
					int channel;
					int this_day;
					this_day = (int)(ssd->current_time/1000000000/3600/24);
					if(this_day>ssd->time_day){
						printf("Day %d begin......\n", this_day);
						ssd->time_day = this_day;
						if((ssd->parameter->dr_switch==1)&&(this_day%ssd->parameter->dr_cycle==0)){
							for(channel=0;channel<ssd->parameter->channel_number;channel++){
								dr_for_channel(ssd, channel);
								}
							}
						}
					//***************************************************************************
					}
				
				if(debug_0918){
					printf("completed requests: %ld\n", ssd->completed_request_count);
					}
				if(end_time-start_time==0)
				{
					printf("the response time is 0?? position 2\n");
					//getchar();
				}
				if (req->operation==READ)
				{
					ssd->read_request_count++;
					ssd->read_avg=ssd->read_avg+(end_time-req->time);
					ssd->newest_read_request_count++;
					ssd->newest_read_avg = ssd->newest_read_avg+(end_time-req->time);
                    unsigned int reqsponse = ssd->read_avg+(req->patch_req_response_time-req->time);
					//==============================================
				} 
				else
				{
                    ssd->save_time += end_time - req->pre_complete_time;
                    ssd->save_sub_count++;
                    if(req->new_write_flag == 1){
                        ssd->new_write_time += (end_time - req->temp_time);
                        ssd->new_write_count++;
                    }else{
                        ssd->update_write_time += (end_time - req->temp_time);
                        ssd->update_read_count++;
                    }
					ssd->write_request_count++;
					ssd->write_avg=ssd->write_avg+(end_time-req->time);
					ssd->newest_write_request_count++;
					ssd->newest_write_avg = ssd->newest_write_avg+(end_time-req->time);
					ssd->last_write_lat = end_time-req->time;
					ssd->last_ten_write_lat[ssd->write_lat_anchor] = end_time-req->time;
					ssd->write_lat_anchor = (ssd->write_lat_anchor+1)%10;
					//--------------------------------------------
                    // Account for batch completion.
                    if(req->patch_req_response_time-req->time < 0){
                        int a = 0;
                    }
                    if(req->patch_req_response_time > end_time){
                        int a = 0 ;
                    }
                    ssd->write_response_time = ssd->write_response_time + (req->patch_req_response_time-req->time);
                    //============================================
					int new_flag = 1;
					int origin, actual_type;
					int num_of_sub = 1;
				}
					delete_req(ssd, &pre_node, &req);
			}else if(flag == 1 && req->completeFlag == 1 && req->now == req->all){
			}
			else
			{	
				pre_node = req;
				req = req->next_node;
			}
		}		
	}
}


/* Count mapped data pages by channel and print their distribution. */
void get_data_distribute(struct ssd_info *ssd){
	unsigned long long *chanData = malloc(ssd->parameter->channel_number * sizeof(unsigned long long));
	memset(chanData, 0, ssd->parameter->channel_number * sizeof(unsigned long long));
	int page_num = ssd->parameter->page_block*ssd->parameter->block_plane*ssd->parameter->plane_die*ssd->parameter->die_chip*ssd->parameter->chip_num;
    // Count each mapped page on its physical channel.
	for(int i = 0; i < page_num; ++i){
		if(ssd->dram->map->map_entry[i].state != 0){
			struct local *location = find_location(ssd, ssd->dram->map->map_entry[i].pn);
			chanData[location->channel]++;
			free(location);
		}
	}
    // Report the number of mapped pages per channel.
	for(int i = 0; i < ssd->parameter->channel_number; ++i){
		printf("%lld\t%lld\n", chanData[i], ssd->dataPlace[i]);
	}
	printf("\n");
	free(chanData);

}

void statistic_output(struct ssd_info *ssd)
{
	unsigned int lpn_count=0,i,j,k,m,p,erase=0,plane_erase=0;
	double gc_energy=0.0;
	extern float aveber ;
#ifdef DEBUG
	printf("enter statistic_output,  current time:%lld\n",ssd->current_time);
#endif

	for(i=0;i<ssd->parameter->channel_number;i++)
	{
		for(j=0;j<ssd->parameter->chip_channel[0];j++)
		{
			for(k=0;k<ssd->parameter->die_chip;k++)
			{
				for(p=0;p<ssd->parameter->plane_die;p++)
				{
					plane_erase=0;
					for(m=0;m<ssd->parameter->block_plane;m++)
					{
						if(ssd->channel_head[i].chip_head[j].die_head[k].plane_head[p].blk_head[m].erase_count>0)
						{
							erase=erase+ssd->channel_head[i].chip_head[j].die_head[k].plane_head[p].blk_head[m].erase_count;
							plane_erase+=ssd->channel_head[i].chip_head[j].die_head[k].plane_head[p].blk_head[m].erase_count;
						}
					}
					fprintf(ssd->outputfile,"the %d channel, %d chip, %d die, %d plane has : %13d erase operations\n",i,j,k,p,plane_erase);
					fprintf(ssd->statisticfile,"the %d channel, %d chip, %d die, %d plane has : %13d erase operations\n",i,j,k,p,plane_erase);
				}
			}
		}
	}
	aveber = (index1 * 0.002013 + index2 * 0.000607) / (index1 + index2);
	fprintf(ssd->outputfile,"\n");
	fprintf(ssd->outputfile,"\n");
	fprintf(ssd->outputfile,"---------------------------statistic data---------------------------\n");	 
	fprintf(ssd->outputfile,"min lsn: %13d\n",ssd->min_lsn);	
	fprintf(ssd->outputfile,"max lsn: %13d\n",ssd->max_lsn);
	fprintf(ssd->outputfile,"read count: %13ld\n",ssd->read_count);	  
	fprintf(ssd->outputfile,"program count: %13ld",ssd->program_count);	
	fprintf(ssd->outputfile,"                        include the flash write count leaded by read requests\n");
	fprintf(ssd->outputfile,"the read operation leaded by un-covered update count: %13d\n",ssd->update_read_count);
	fprintf(ssd->outputfile,"erase count: %13ld\n",ssd->erase_count);
	fprintf(ssd->outputfile,"direct erase count: %13ld\n",ssd->direct_erase_count);
	fprintf(ssd->outputfile,"copy back count: %13ld\n",ssd->copy_back_count);
	fprintf(ssd->outputfile,"multi-plane program count: %13ld\n",ssd->m_plane_prog_count);
	fprintf(ssd->outputfile,"multi-plane read count: %13ld\n",ssd->m_plane_read_count);
	fprintf(ssd->outputfile,"interleave write count: %13ld\n",ssd->interleave_count);
	fprintf(ssd->outputfile,"interleave read count: %13ld\n",ssd->interleave_read_count);
	fprintf(ssd->outputfile,"interleave two plane and one program count: %13ld\n",ssd->inter_mplane_prog_count);
	fprintf(ssd->outputfile,"interleave two plane count: %13ld\n",ssd->inter_mplane_count);
	fprintf(ssd->outputfile,"gc copy back count: %13ld\n",ssd->gc_copy_back);
	fprintf(ssd->outputfile,"write flash count: %13ld\n",ssd->write_flash_count);
	//=================================================================
	fprintf(ssd->outputfile,"write LSB count: %13ld\n",ssd->write_lsb_count);
	fprintf(ssd->outputfile,"write MSB count: %13ld\n",ssd->write_msb_count);
	//=================================================================
	fprintf(ssd->outputfile,"interleave erase count: %13ld\n",ssd->interleave_erase_count);
	fprintf(ssd->outputfile,"multiple plane erase count: %13ld\n",ssd->mplane_erase_conut);
	fprintf(ssd->outputfile,"interleave multiple plane erase count: %13ld\n",ssd->interleave_mplane_erase_count);
	fprintf(ssd->outputfile,"read request count: %13d\n",ssd->read_request_count);
	fprintf(ssd->outputfile,"write request count: %13d\n",ssd->write_request_count);
	fprintf(ssd->outputfile,"read request average size: %13f\n",ssd->ave_read_size);
	fprintf(ssd->outputfile,"write request average size: %13f\n",ssd->ave_write_size);
	fprintf(ssd->outputfile,"read request average response time: %lld\n",ssd->read_avg/ssd->read_request_count);
	fprintf(ssd->outputfile,"write request average response time: %lld\n",ssd->write_avg/ssd->write_request_count);
	fprintf(ssd->outputfile,"buffer read hits: %13ld\n",ssd->dram->buffer->read_hit);
	fprintf(ssd->outputfile,"buffer read miss: %13ld\n",ssd->dram->buffer->read_miss_hit);
	fprintf(ssd->outputfile,"buffer write hits: %13ld\n",ssd->dram->buffer->write_hit);
	fprintf(ssd->outputfile,"buffer write miss: %13ld\n",ssd->dram->buffer->write_miss_hit);
	fprintf(ssd->outputfile,"erase: %13d\n",erase);
	fprintf(ssd->outputfile,"sub_request_all: %13ld, sub_request_success: %13ld\n", ssd->sub_request_all, ssd->sub_request_success);
    fprintf(ssd->outputfile,"new write ratio: %13d\n",ssd->ssd4_count);
    fprintf(ssd->outputfile,"old write ratio: %13d\n",ssd->ssd3_count);
    fflush(ssd->outputfile);

	fclose(ssd->outputfile);


	fprintf(ssd->statisticfile,"\n");
	fprintf(ssd->statisticfile,"\n");
	fprintf(ssd->statisticfile,"---------------------------statistic data---------------------------\n");
	fprintf(ssd->statisticfile,"page_move_count: %d\n",ssd->page_move_count);
	fprintf(ssd->statisticfile,"all need recovery and invalid: %lld  %lld\n",ssd->needRecoveryAll, ssd->needRecoveryInvalid);
	fprintf(ssd->statisticfile,"recover %lld \n", ssd->current_time - ssd->recoveryTime);
	fprintf(ssd->statisticfile,"wl_page_move_count: %d\n",ssd->wl_page_move_count);	
	fprintf(ssd->statisticfile,"rr_page_move_count: %d\n",ssd->rr_page_move_count);	
	fprintf(ssd->statisticfile,"min lsn: %13d\n",ssd->min_lsn);	
	fprintf(ssd->statisticfile,"max lsn: %13d\n",ssd->max_lsn);
	fprintf(ssd->statisticfile,"read count: %13ld\n",ssd->read_count);	  
	fprintf(ssd->statisticfile,"program count: %13ld",ssd->program_count);	  
	fprintf(ssd->statisticfile,"                        include the flash write count leaded by read requests\n");
	fprintf(ssd->statisticfile,"the read operation leaded by un-covered update count: %13d\n",ssd->update_read_count);
	fprintf(ssd->statisticfile,"wl_request: %13d\n",ssd->wl_request);
	fprintf(ssd->statisticfile,"erase count: %13ld\n",ssd->erase_count);	
	fprintf(ssd->statisticfile,"rr_erase count: %13d\n",ssd->rr_erase_count);
	fprintf(ssd->statisticfile,"wl_erase count: %13d\n",ssd->wl_erase_count);	
	fprintf(ssd->statisticfile,"normal_erase count: %13d\n",ssd->normal_erase);
	fprintf(ssd->statisticfile,"direct erase count: %13ld\n",ssd->direct_erase_count);
	fprintf(ssd->statisticfile,"copy back count: %13ld\n",ssd->copy_back_count);
	fprintf(ssd->statisticfile,"multi-plane program count: %13ld\n",ssd->m_plane_prog_count);
	fprintf(ssd->statisticfile,"multi-plane read count: %13ld\n",ssd->m_plane_read_count);
	fprintf(ssd->statisticfile,"interleave count: %13ld\n",ssd->interleave_count);
	fprintf(ssd->statisticfile,"interleave read count: %13ld\n",ssd->interleave_read_count);
	fprintf(ssd->statisticfile,"interleave two plane and one program count: %13ld\n",ssd->inter_mplane_prog_count);
	fprintf(ssd->statisticfile,"interleave two plane count: %13ld\n",ssd->inter_mplane_count);
	fprintf(ssd->statisticfile,"gc copy back count: %13ld\n",ssd->gc_copy_back);
	fprintf(ssd->statisticfile,"write flash count: %13ld\n",ssd->write_flash_count);
	//=================================================================
	fprintf(ssd->statisticfile,"write LSB count: %13ld\n",ssd->write_lsb_count);
	fprintf(ssd->statisticfile,"write CSB count: %13ld\n",ssd->write_csb_count);
	fprintf(ssd->statisticfile,"write MSB count: %13ld\n",ssd->write_msb_count);
	//=================================================================
	fprintf(ssd->statisticfile,"waste page count: %13ld\n",ssd->waste_page_count);
	fprintf(ssd->statisticfile,"interleave erase count: %13ld\n",ssd->interleave_erase_count);
	fprintf(ssd->statisticfile,"multiple plane erase count: %13ld\n",ssd->mplane_erase_conut);
	fprintf(ssd->statisticfile,"interleave multiple plane erase count: %13ld\n",ssd->interleave_mplane_erase_count);
	fprintf(ssd->statisticfile,"read request count: %13d\n",ssd->read_request_count);
	fprintf(ssd->statisticfile,"write request count: %13d\n",ssd->write_request_count);
	fprintf(ssd->statisticfile,"read request average size: %13f\n",ssd->ave_read_size);
	fprintf(ssd->statisticfile,"write request average size: %13f\n",ssd->ave_write_size);
	fprintf(ssd->statisticfile,"read request average response time: %llu\n",ssd->read_avg/((unsigned long long)ssd->read_request_count));
	fprintf(ssd->statisticfile,"write request average response time: %llu\n",ssd->write_avg/((unsigned long long)ssd->write_request_count));
    fprintf(ssd->statisticfile,"new write request average response time: %llu\n",ssd->write_response_time/((unsigned long long)ssd->write_request_count));
	fprintf(ssd->statisticfile,"I/O response time: %llu\n",ssd->write_avg + ssd->read_avg);
    fprintf(ssd->statisticfile,"new I/O response time: %llu\n",ssd->write_response_time + ssd->read_avg);
	if(ssd->write_request_count_l==0){
		fprintf(ssd->statisticfile,"large write request average response time: 0\n");
		}
	else{
		fprintf(ssd->statisticfile,"large write request average response time: %llu\n",ssd->write_avg_l/((unsigned long long)ssd->write_request_count_l));
		}
	fprintf(ssd->statisticfile,"buffer read hits: %13ld\n",ssd->dram->buffer->read_hit);
	fprintf(ssd->statisticfile,"buffer read miss: %13ld\n",ssd->dram->buffer->read_miss_hit);
	fprintf(ssd->statisticfile,"buffer write hits: %13ld\n",ssd->dram->buffer->write_hit);
	fprintf(ssd->statisticfile,"buffer write miss: %13ld\n",ssd->dram->buffer->write_miss_hit);
    fprintf(ssd->statisticfile,"buffer1 write hits: %13ld\n",ssd->dram->SSD1_buffer->write_hit);
    fprintf(ssd->statisticfile,"buffer1 write miss: %13ld\n",ssd->dram->SSD1_buffer->write_miss_hit);
    fprintf(ssd->statisticfile,"buffer2 write hits: %13ld\n",ssd->dram->SSD2_buffer->write_hit);
    fprintf(ssd->statisticfile,"buffer2 write miss: %13ld\n",ssd->dram->SSD2_buffer->write_miss_hit);
    fprintf(ssd->statisticfile,"buffer3 write hits: %13ld\n",ssd->dram->SSD3_buffer->write_hit);
    fprintf(ssd->statisticfile,"buffer3 write miss: %13ld\n",ssd->dram->SSD3_buffer->write_miss_hit);
    fprintf(ssd->statisticfile,"buffer4 write hits: %13ld\n",ssd->dram->SSD4_buffer->write_hit);
    fprintf(ssd->statisticfile,"buffer4 write miss: %13ld\n",ssd->dram->SSD4_buffer->write_miss_hit);
    long hit = ssd->dram->SSD1_buffer->write_hit+ssd->dram->SSD2_buffer->write_hit+ssd->dram->SSD3_buffer->write_hit+ssd->dram->SSD4_buffer->write_hit;
    long miss = ssd->dram->SSD1_buffer->write_miss_hit+ssd->dram->SSD2_buffer->write_miss_hit+ssd->dram->SSD3_buffer->write_miss_hit+ssd->dram->SSD4_buffer->write_miss_hit;
    fprintf(ssd->statisticfile,"buffer hit rate: %lf\n", 1.0*hit/(hit+miss));
	fprintf(ssd->statisticfile,"channel1_read: %13ld\n",ssd->channel_head[0].read_num);
	fprintf(ssd->statisticfile,"channel2_read: %13ld\n",ssd->channel_head[1].read_num);
	fprintf(ssd->statisticfile,"channel3_read: %13ld\n",ssd->channel_head[2].read_num);
	fprintf(ssd->statisticfile,"channel4_read: %13ld\n",ssd->channel_head[3].read_num);
	fprintf(ssd->statisticfile,"channel5_read: %13ld\n",ssd->channel_head[4].read_num);
	fprintf(ssd->statisticfile,"channel6_read: %13ld\n",ssd->channel_head[5].read_num);
	fprintf(ssd->statisticfile,"channel7_read: %13ld\n",ssd->channel_head[6].read_num);
	fprintf(ssd->statisticfile,"channel8_read: %13ld\n",ssd->channel_head[7].read_num);
	fprintf(ssd->statisticfile,"buffer write free: %13ld\n",ssd->dram->buffer->write_free);
	fprintf(ssd->statisticfile,"buffer eject: %13ld\n",ssd->dram->buffer->eject);
	fprintf(ssd->statisticfile,"erase: %13d\n",erase);
    fprintf(ssd->statisticfile,"host1 max_length: %13ld\n",ssd->ssd1_count);
    fprintf(ssd->statisticfile,"new_write: %13ld\n",ssd->ssd2_count);
    fprintf(ssd->statisticfile,"update_write: %13ld\n",ssd->ssd3_count);
    fprintf(ssd->statisticfile,"ssd1_max:%ld\n",ssd->max_ssd1);
    fprintf(ssd->statisticfile,"ssd2_max:%ld\n",ssd->max_ssd2);
    fprintf(ssd->statisticfile,"ssd3_max:%ld\n",ssd->max_ssd3);
    fprintf(ssd->statisticfile,"ssd4_max:%ld\n",ssd->max_ssd4);
	fprintf(ssd->statisticfile,"SSD1_max_bloked:%f\n",(double)ssd->dram->SSD1_buffer->Max_Blocked_Count);
	fprintf(ssd->statisticfile,"SSD2_max_bloked:%f\n",(double)ssd->dram->SSD2_buffer->Max_Blocked_Count);
	fprintf(ssd->statisticfile,"SSD3_max_bloked:%f\n",(double)ssd->dram->SSD3_buffer->Max_Blocked_Count);
	fprintf(ssd->statisticfile,"SSD4_max_bloked:%f\n",(double)ssd->dram->SSD4_buffer->Max_Blocked_Count);
	fprintf(ssd->statisticfile,"SSD1_blocked_ave:%f\n",(double)ssd->dram->SSD1_buffer->total_blocked_count/ssd->dram->SSD1_buffer->blocked_trigger_count);
	fprintf(ssd->statisticfile,"SSD2_blocked_ave:%f\n",(double)ssd->dram->SSD2_buffer->total_blocked_count/ssd->dram->SSD2_buffer->blocked_trigger_count);
	fprintf(ssd->statisticfile,"SSD3_blocked_ave:%f\n",(double)ssd->dram->SSD3_buffer->total_blocked_count/ssd->dram->SSD3_buffer->blocked_trigger_count);
	fprintf(ssd->statisticfile,"SSD4_blocked_ave:%f\n",(double)ssd->dram->SSD4_buffer->total_blocked_count/ssd->dram->SSD4_buffer->blocked_trigger_count);
	fprintf(ssd->statisticfile,"SSD1_last_sub_count:%f\n",(double)ssd->dram->SSD1_buffer->Last_blocked_sub_count);
	fprintf(ssd->statisticfile,"SSD2_last_sub_count:%f\n",(double)ssd->dram->SSD2_buffer->Last_blocked_sub_count);
	fprintf(ssd->statisticfile,"SSD3_last_sub_count:%f\n",(double)ssd->dram->SSD3_buffer->Last_blocked_sub_count);
	fprintf(ssd->statisticfile,"SSD4_last_sub_count:%f\n",(double)ssd->dram->SSD4_buffer->Last_blocked_sub_count);
	fprintf(ssd->statisticfile,"SSD1_ave_time:%f\n",(double)ssd->dram->SSD1_buffer->total_time_service_sub/ssd->dram->SSD1_buffer->total_sub_count);
	fprintf(ssd->statisticfile,"SSD2_ave_time:%f\n",(double)ssd->dram->SSD2_buffer->total_time_service_sub/ssd->dram->SSD2_buffer->total_sub_count);
	fprintf(ssd->statisticfile,"SSD3_ave_time:%f\n",(double)ssd->dram->SSD3_buffer->total_time_service_sub/ssd->dram->SSD3_buffer->total_sub_count);
	fprintf(ssd->statisticfile,"SSD4_ave_time:%f\n",(double)ssd->dram->SSD4_buffer->total_time_service_sub/ssd->dram->SSD4_buffer->total_sub_count);
    fprintf(ssd->statisticfile,"SSD1_total_time:%llu\n",ssd->dram->SSD1_buffer->total_time_service_sub);
    fprintf(ssd->statisticfile,"SSD2_total_time:%llu\n",ssd->dram->SSD2_buffer->total_time_service_sub);
    fprintf(ssd->statisticfile,"SSD3_total_time:%llu\n",ssd->dram->SSD3_buffer->total_time_service_sub);
    fprintf(ssd->statisticfile,"SSD4_total_time:%llu\n",ssd->dram->SSD4_buffer->total_time_service_sub);
    fprintf(ssd->statisticfile,"FootPrint_count:%d\n",ssd->footPrint_count);
	fprintf(ssd->statisticfile,"new_write_count:%d\n",ssd->new_page_count);
	fprintf(ssd->statisticfile, "RRcount: %13d\n", RRcount);

	fprintf(ssd->statisticfile,"sub_request_all: %13ld, sub_request_success: %13ld\n", ssd->sub_request_all, ssd->sub_request_success);
	fprintf(ssd->statisticfile, "index1: %13d\n", index1);
	fprintf(ssd->statisticfile, "index2: %13d\n", index2);
	fprintf(ssd->statisticfile, "aveber: %9f\n", aveber);
	fprintf(ssd->statisticfile,"\n\n\n");

	double available_capacity=0;
	
	for (i = 0; i < ssd->parameter->channel_number; i++)
	{	
		int validData = 0;
		for (j = 0; j < ssd->parameter->chip_num / ssd->parameter->channel_number; j++)
		{
			for (k = 0; k < ssd->parameter->die_chip; k++)
			{
				for (m = 0; m < ssd->parameter->plane_die; m++)
				{
					available_capacity += ssd->channel_head[i].chip_head[j].die_head[k].plane_head[m].free_page;
					
				}
			}
		}
		printf("%d\n", validData);
	}
	printf("available capacity:%f\n", available_capacity/(ssd->parameter->channel_number*ssd->parameter->chip_channel[0]*ssd->parameter->die_chip*ssd->parameter->plane_die*ssd->parameter->block_plane*ssd->parameter->page_block)); 
	printf("%lld\t%lld\n", ssd->raidWriteCount[0], ssd->raidWriteCount[1]);
	
	fprintf(ssd->statisticfile,"number of vaild page be changed: %ld\n",ssd->invaild_page_of_change);
	ssd->invaild_page_of_all += ssd->invaild_page_of_change;
	fprintf(ssd->statisticfile,"number of vaild page when gc be created: %ld\n",ssd->invaild_page_of_all);
	fprintf(ssd->statisticfile,"rate is : %lf\n", ((double)(ssd->invaild_page_of_change)) / ((double)(ssd->invaild_page_of_all)));
	fprintf(ssd->statisticfile,"number of frequently write: %ld\n",ssd->frequently_count);
	fprintf(ssd->statisticfile,"number of not frequently write: %ld\n",ssd->Nofrequently_count);
	fprintf(ssd->statisticfile,"when ssdsim finish the number of ssd->request: %d\n",ssd->gc_request);
	fflush(ssd->statisticfile);
	printf("%lld %lld %lld %lld\n",  ssd->read1, ssd->read2, ssd->read3, ssd->read4);
	fprintf(ssd->statisticfile,"parityChange %lld\n", ssd->parityChange);

	fprintf(ssd->statisticfile,"all gcInterval128 %lld\n", ssd->gcInterval128);
	fprintf(ssd->statisticfile,"gcInterval128 %lld\n", ssd->gcInterval128 / 128);
	fprintf(ssd->statisticfile,"all  gcInterval256 %lld\n", ssd->gcInterval256);
	fprintf(ssd->statisticfile,"gcInterval256 %lld\n", ssd->gcInterval256 / 256);
	
	printf("pageMoveRaid %lld\n", ssd->pageMoveRaid);
	printf("parityChange %lld\n", ssd->parityChange);
	fprintf(ssd->statisticfile,"write\n");
	for(i = 0; i < ssd->parameter->chip_channel[0] * ssd->parameter->channel_number; ++i){
		fprintf(ssd->statisticfile,"%lld\t", ssd->chipWrite[i]);
	}
	fprintf(ssd->statisticfile,"\n");
	fprintf(ssd->statisticfile,"gc\n");
	for(i = 0; i < ssd->parameter->chip_channel[0] * ssd->parameter->channel_number; ++i){
		fprintf(ssd->statisticfile,"%lld\t", ssd->chipGc[i]);
	}
	fprintf(ssd->statisticfile,"\nchannelWorkload:\n");
	for(i = 0; i < ssd->parameter->channel_number ; ++i){
		fprintf(ssd->statisticfile, "%lld\t", ssd->channelWorkload[i]);	
	}
	printf("\nget ppn %d\n", ssd->getPpnCount);
	printf("avg block %f\n", ((double)ssd->allBlockReq) / ssd->erase_count);
	fprintf(ssd->statisticfile,"\navg block %f\n", ((double)ssd->allBlockReq) / ssd->erase_count);
	fprintf(ssd->statisticfile,"\n");
	fclose(ssd->statisticfile);
	fclose(ssd->raidOutfile);
	fclose(ssd->gcIntervalFile);
	fclose(ssd->gcCreateRequest);
    fclose(ssd->motivate1);
    fclose(ssd->motivate3);
    fclose(ssd->tailFile);
	get_data_distribute(ssd);
	printf("\n");
}

void statistic_output_easy(struct ssd_info *ssd, unsigned long completed_requests_num){
	unsigned int lpn_count=0,i,j,k,m,erase=0,plane_erase=0;
	double gc_energy=0.0;
#ifdef DEBUG
	fprintf(ssd->debugfile,"enter statistic_output,  current time:%lld\n",ssd->current_time);
	//printf("enter statistic_output,  current time:%lld\n",ssd->current_time);
#endif
	unsigned long read_avg_lat, write_avg_lat, write_avg_lat_l;
	if(ssd->newest_read_request_count==0){
		read_avg_lat=0;
		}
	else{
		read_avg_lat=ssd->newest_read_avg/ssd->newest_read_request_count;
		}
	if(ssd->newest_write_request_count==0){
		write_avg_lat=0;
		}
	else{
		write_avg_lat=ssd->newest_write_avg/ssd->newest_write_request_count;
		}
	if(ssd->newest_write_request_num_l==0){
		write_avg_lat_l=0;
		}
	else{
		write_avg_lat_l = ssd->newest_write_avg_l/ssd->newest_write_request_num_l;
		}
	fprintf(ssd->statisticfile, "%ld, %16lld, %13ld, %13ld, %13ld, %13ld, %13ld, %13ld, ", completed_requests_num, ssd->current_time, ssd->erase_count, read_avg_lat, write_avg_lat,ssd->newest_write_lsb_count,ssd->newest_write_csb_count,ssd->newest_write_msb_count);
	fprintf(ssd->statisticfile, "%13ld, %13d, %13ld, %13d, %13d, ", ssd->fast_gc_count, ssd->moved_page_count, ssd->free_lsb_count, ssd->newest_read_request_count, ssd->newest_write_request_count);
	fprintf(ssd->statisticfile, "%13d, %13d, %13d, %13d, ", ssd->newest_write_request_completed_with_same_type_pages, ssd->newest_req_with_lsb, ssd->newest_req_with_csb, ssd->newest_req_with_msb);
	fprintf(ssd->statisticfile, "% 13d, %13d, %13d, %13d, %13d, %13ld\n", ssd->newest_write_request_num_l, ssd->newest_write_request_completed_with_same_type_pages_l, ssd->newest_req_with_lsb_l, ssd->newest_req_with_csb_l, ssd->newest_req_with_msb_l, write_avg_lat_l);
	
	fflush(ssd->statisticfile);
}


/* Count the set bits in a sector mask. */
unsigned int size(unsigned int stored)
{
	unsigned int i,total=0,mask=0x80000000;

	#ifdef DEBUG
	printf("enter size\n");
	#endif
	for(i=1;i<=32;i++)
	{
		if(stored & mask) total++;
		stored<<=1;
	}
	#ifdef DEBUG
	    printf("leave size\n");
    #endif
    return total;
}


/* Count the sectors in the transfer mask that also fall within the host request. */
unsigned int transfer_size(struct ssd_info *ssd,int need_distribute,unsigned int lpn,struct request *req)
{
	unsigned int first_lpn,last_lpn,state,trans_size;
	unsigned int mask=0,offset1=0,offset2=0;

	first_lpn=req->lsn/ssd->parameter->subpage_page;
	last_lpn=(req->lsn+req->size-1)/ssd->parameter->subpage_page;

	mask=~(0xffffffff<<(ssd->parameter->subpage_page));
	state=mask;
	if(lpn==first_lpn)
	{
		offset1=ssd->parameter->subpage_page-((lpn+1)*ssd->parameter->subpage_page-req->lsn);
		state=state&(0xffffffff<<offset1);
	}
	if(lpn==last_lpn)
	{
		offset2=ssd->parameter->subpage_page-((lpn+1)*ssd->parameter->subpage_page-(req->lsn+req->size));
		state=state&(~(0xffffffff<<offset2));
	}

	trans_size=size(state&need_distribute);

	return trans_size;
}


/* Find the earliest pending channel or chip transition after the current simulation
 * time. */
int64_t find_nearest_event(struct ssd_info *ssd)
{
    int64_t next = MAX_INT64;
    for (unsigned int i = 0; i < ssd->parameter->channel_number; ++i) {
        const struct channel_info *channel = &ssd->channel_head[i];
        if (channel->next_state == CHANNEL_IDLE) {
            int64_t at = channel->next_state_predict_time;
            if (at > ssd->current_time && at < next)
                next = at;
        }

        for (unsigned int j = 0; j < ssd->parameter->chip_channel[i]; ++j) {
            const struct chip_info *chip = &channel->chip_head[j];
            if (chip->next_state == CHIP_IDLE || chip->next_state == CHIP_DATA_TRANSFER) {
                int64_t at = chip->next_state_predict_time;
                if (at > ssd->current_time && at < next)
                    next = at;
            }
        }
    }
    /* A busy CPU can complete at or before the earliest flash event. */
    if (ssd->cpu_current_state != CPU_IDLE && ssd->cpu_next_state_predict_time <= next)
        next = ssd->cpu_next_state_predict_time;
    return next;
}

/* Release storage allocated for the simulation. */
void free_all_node(struct ssd_info *ssd)
{
	unsigned int i,j,k,l,n;
	struct buffer_group *pt=NULL;
	struct direct_erase * erase_node=NULL;
	unsigned long long StripeNum =  ssd->parameter->page_block * ssd->parameter->block_plane * ssd->parameter->plane_die * ssd->parameter->die_chip;
	unsigned long long chipNum = ssd->parameter->chip_channel[0] * ssd->parameter->channel_number;
	printf("free_all_node\n");
	if (ssd->dram_file != NULL) {
		fclose(ssd->dram_file);
		ssd->dram_file = NULL;
	}
	for (i=0;i<ssd->parameter->channel_number;i++)
	{
		for (j=0;j<ssd->parameter->chip_channel[0];j++)
		{
			for (k=0;k<ssd->parameter->die_chip;k++)
			{
				for (l=0;l<ssd->parameter->plane_die;l++)
				{
					for (n=0;n<ssd->parameter->block_plane;n++)
					{
						free(ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[n].page_head);
						ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[n].page_head=NULL;
					}
					free(ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head);
					ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head=NULL;
					while(ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].erase_node!=NULL)
					{
						erase_node=ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].erase_node;
						ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].erase_node=erase_node->next_node;
						free(erase_node);
						erase_node=NULL;
					}
				}
				
				free(ssd->channel_head[i].chip_head[j].die_head[k].plane_head);
				ssd->channel_head[i].chip_head[j].die_head[k].plane_head=NULL;
			}
			free(ssd->channel_head[i].chip_head[j].die_head);
			ssd->channel_head[i].chip_head[j].die_head=NULL;
		}
		free(ssd->channel_head[i].chip_head);
		ssd->channel_head[i].chip_head=NULL;
	}
	free(ssd->channel_head);
	ssd->channel_head=NULL;
	
	
	//avlTreeDestroy( ssd->dram->buffer);
	hash_destroy(ssd->dram->buffer);
	ssd->dram->buffer=NULL;

	
	for(i = 0; i < StripeNum; i++){
		free(ssd->trip2Page[i].lpn);
		free(ssd->trip2Page[i].check);		
	}
	free(ssd->preRequestArriveTime);
	free(ssd->chipWrite);
	free(ssd->trip2Page);
	free(ssd->page2Trip);
	free(ssd->stripe.req);
	free(ssd->raidReq);
	free(ssd->dram->map->map_entry);
	ssd->dram->map->map_entry=NULL;
	free(ssd->dram->map);
	ssd->dram->map=NULL;
	free(ssd->dram);
	ssd->dram=NULL;
	free(ssd->parameter);
	ssd->parameter=NULL;
	
	free(ssd);
	ssd=NULL;
}


/* Age the SSD by marking the configured fraction of each plane's pages as used and
 * invalid. */
struct ssd_info *make_aged(struct ssd_info *ssd)
{
	unsigned int i,j,k,l,m,n,ppn;
	int threshould,flag=0;
    
	if (ssd->parameter->aged==1)
	{
		// Calculate the target number of aged pages in a plane.
		threshould=(int)(ssd->parameter->block_plane*ssd->parameter->page_block*ssd->parameter->aged_ratio);  
		for (i=0;i<ssd->parameter->channel_number;i++)
			for (j=0;j<ssd->parameter->chip_channel[i];j++)
				for (k=0;k<ssd->parameter->die_chip;k++)
					for (l=0;l<ssd->parameter->plane_die;l++)
					{  
						flag=0;
						for (m=0;m<ssd->parameter->block_plane;m++)
						{  
							if (flag>=threshould)
							{
								break;
							}
							for (n=0;n<(ssd->parameter->page_block*ssd->parameter->aged_ratio+1);n++)
							{  
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].page_head[n].valid_state=0;        // Clear both masks to mark this page invalid and unavailable.
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].page_head[n].free_state=0;         // Clear both masks to mark this page invalid and unavailable.
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].page_head[n].lpn=0;  // The invalid page no longer represents a live LPN.
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].free_page_num--;
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].invalid_page_num++;
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].last_write_page++;
								ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].free_page--;
								flag++;
								if(n%3==0){
									ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].last_write_lsb=n;
									ssd->free_lsb_count--;
									ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].free_lsb_num--;
									//ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].free_page_num--;
									ssd->write_lsb_count++;
									ssd->newest_write_lsb_count++;
									ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].free_lsb_num--;
									}
								else if(n%3==2){
									ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].last_write_msb=n;
									ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].free_msb_num--;
									//ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].free_page_num--;
									ssd->write_msb_count++;
									ssd->free_msb_count--;
									ssd->newest_write_msb_count++;
									}
								else{
									ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].last_write_csb=n;
									ssd->channel_head[i].chip_head[j].die_head[k].plane_head[l].blk_head[m].free_csb_num--;
									ssd->write_csb_count++;
									ssd->free_csb_count--;
									ssd->newest_write_csb_count++;
									}
								ppn=find_ppn(ssd,i,j,k,l,m,n);
							
							}
						} 
					}	 
	}  
	else
	{
		return ssd;
	}

	return ssd;
}

int get_old_zwh(struct ssd_info *ssd){
	int cn_id, cp_id, di_id, pl_id;
	printf("Enter get_old_zwh.\n");
	for(cn_id=0;cn_id<ssd->parameter->channel_number;cn_id++){
		//printf("channel %d\n", cn_id);
		for(cp_id=0;cp_id<ssd->parameter->chip_channel[0];cp_id++){
			//printf("chip %d\n", cp_id);
			for(di_id=0;di_id<ssd->parameter->die_chip;di_id++){
				//printf("die %d\n", di_id);
				for(pl_id=0;pl_id<ssd->parameter->plane_die;pl_id++){
					//printf("channel %d, chip %d, die %d, plane %d: ", cn_id, cp_id, di_id, pl_id);
					int active_block, ppn, lpn;
					struct local *location;
					lpn = 0;
					while(ssd->channel_head[cn_id].chip_head[cp_id].die_head[di_id].plane_head[pl_id].free_page > (ssd->parameter->page_block*ssd->parameter->block_plane)*0.3){
						if(find_active_block(ssd,cn_id,cp_id,di_id,pl_id)==FAILURE)
							{
								printf("Wrong in get_old_zwh, find_active_block\n");	
								return 0;
							}
						active_block=ssd->channel_head[cn_id].chip_head[cp_id].die_head[di_id].plane_head[pl_id].active_block;
						if(write_page(ssd,cn_id,cp_id,di_id,pl_id,active_block,&ppn)==ERROR)
							{
								return 0;
							}
						location=find_location(ssd,ppn);
						ssd->program_count++;
						ssd->channel_head[cn_id].program_count++;
						ssd->channel_head[cn_id].chip_head[cp_id].program_count++;	
						ssd->channel_head[cn_id].chip_head[cp_id].die_head[di_id].plane_head[pl_id].blk_head[active_block].page_head[location->page].lpn=0;
						ssd->channel_head[cn_id].chip_head[cp_id].die_head[di_id].plane_head[pl_id].blk_head[active_block].page_head[location->page].valid_state=0;
						ssd->channel_head[cn_id].chip_head[cp_id].die_head[di_id].plane_head[pl_id].blk_head[active_block].page_head[location->page].free_state=0;
						ssd->channel_head[cn_id].chip_head[cp_id].die_head[di_id].plane_head[pl_id].blk_head[active_block].invalid_page_num++;
						free(location);
						location=NULL;
						}
					//printf("%d\n", ssd->channel_head[cn_id].chip_head[cp_id].die_head[di_id].plane_head[pl_id].free_page);
					}
				}
			}
		}
	printf("Exit get_old_zwh.\n");
}

void creat_write_sub_for_raid(struct ssd_info* ssd, int lpn, unsigned int state, struct request* req, unsigned int mask){
    unsigned int i, j;
    struct request *nowreq = ssd->request_queue;
    struct sub_request *sub, *psub;
    int channel = -1;
    int raidid = 0;
    while(nowreq && channel == -1){
        if(nowreq->operation == WRITE){
            sub	= nowreq->subs;
            while(sub && channel == -1){
                if(sub->lpn == lpn && sub->current_state==SR_WAIT){
                    sub->state |= state;
                    sub->size = size(sub->state);
//					req->all--;
                    req->MergeFlag = 1;
                    channel = sub->location->channel;
                    raidid = sub->raidNUM;

                }
                sub = sub->next_subs;
            }
        }
        nowreq = nowreq->next_node;
    }
    sub	= ssd->raidReq->subs;
    while(sub && channel == -1){
        if(sub->lpn == lpn && sub->current_state==SR_WAIT){
            sub->state |= state;
            sub->size = size(sub->state);
//			req->all--;
            req->MergeFlag = 1;
            channel = sub->location->channel;
            raidid = sub->raidNUM;
        }
        sub = sub->next_subs;
    }

    if(channel != -1){
        sub = create_recovery_sub_write(ssd, channel, 0 ,0 ,0 ,0 ,0);
        ssd->raidReq->subs = ssd->raidReq->subs->next_subs;
        sub->next_subs = req->subs;
        req->subs = sub;
        sub->raidNUM = raidid;
        return;
    }
    // Search earlier entries in this stripe for a write to the same LPN.
    for(i = 0 ; i < ssd->stripe.now; ++i){
        if(lpn == ssd->stripe.req[i].lpn){
            ssd->stripe.req[i].state |= state;
            req->all--;
            req->MergeFlag = 1;// Mark the request as merged.
            ssd->stripe.req[i].lpnCount++;
            return;
        }
    }

    if(ssd->raid_lpn_pos == ssd->stripe.check){
        ssd->raid_lpn_pos++;
    }
    ssd->create_raid_lpn[ssd->raid_lpn_pos++] = lpn;
	ssd->stripe.req[ssd->stripe.now].lpn = lpn;
	ssd->stripe.req[ssd->stripe.now].state = state;
	ssd->stripe.req[ssd->stripe.now].req = req;
    if(++ssd->stripe.now == (ssd->stripe.all-1)){  // Once the data positions are full, complete the stripe and prepare the next one.
		for(int pos = 0;pos < STRIPENUM;pos++){
            ssd->create_raid_lpn[pos] = -1;
        }
        ssd->raid_lpn_pos = 0;
        unsigned int i, j;
		while(ssd->trip2Page[ssd->stripe.nowStripe].using || ssd->stripe.nowStripe == 0 || ssd->stripe.nowStripe == ssd->stripe.allStripe){
			if(++ssd->stripe.nowStripe == ssd->stripe.allStripe || ssd->stripe.nowStripe == 0)
				ssd->stripe.nowStripe = 1;
		}
		ssd->trip2Page[ssd->stripe.nowStripe].PChannel = -1;
		if(ssd->channelToken % STRIPENUM){//#define STRIPENUM 4
//			abort();
            ssd->channelToken = 0;
		}
        int free_patchID = -1;
        int raidID = ssd->stripe.nowStripe;
        int patch_full = 0;
        for(int k = 0;k < ssd->patchs;k++) // Find a slot for this batch of requests.
        {
            if(ssd->stripe_patchs[k].raidID == 0)
            {
                free_patchID = k;
                ssd->stripe_patchs[free_patchID].raidID = raidID;
                ssd->stripe_patchs[free_patchID].begin_time = ssd->current_time;
                patch_full = 1;
                break;
            }
        }
        if(patch_full==0)
        {
            printf("patchs array if full!");
        }
        ssd->stripe_patchs[free_patchID].target_change = 4;

		j = ssd->stripe.nowStripe;
		int max = 0;
        int sub_pos = 0;
		for(i = 0; i < ssd->stripe.all; ++i){
			struct sub_request *sub;
			if(i == ssd->stripe.check){
                psub = creat_buffer_sub_request(ssd, ssd->stripe.checkLpn , size(mask), mask,\
					req, WRITE, TARGET_LSB, ssd->stripe.nowStripe);
                psub->sub_id = ssd->sub_ID++;
                psub->last_sub = 0;
                psub->completed_state = 0;
				if(psub->location->channel % ssd->stripe.all != i){
					printf("sub->location->channel %d %d", sub->location->channel, i);
					abort();
				}
                int psub_channel = -1;
                psub_channel = psub->location->channel;
                insert_buffer(ssd,psub_channel,ssd->stripe.checkLpn,mask,NULL,req,psub,1,0);

				XOR_process(ssd, 16);
			}else{
				j %= (ssd->stripe.all - 1);
                sub = creat_buffer_sub_request(ssd, ssd->stripe.req[j].lpn, size(ssd->stripe.req[j].state), ssd->stripe.req[j].state,\
								req, req->operation, TARGET_LSB, ssd->stripe.nowStripe);
                sub->sub_id = ssd->sub_ID++;
                sub->first_write = 1;
                sub->last_sub = 0;
                sub->completed_state = 0;
				if(sub->location->channel % ssd->stripe.all != i){
					printf("sub->location->channel %d %d", sub->location->channel, i);
					abort();
				}
                int sub_channel = -1;
                sub_channel = sub->location->channel;

                insert_buffer(ssd,sub_channel,ssd->stripe.req[j].lpn,ssd->stripe.req[j].state,NULL,req,sub,1,0);
				ssd->trip2Page[ssd->stripe.nowStripe].lpn[j] = ssd->stripe.req[j].lpn;
				ssd->trip2Page[ssd->stripe.nowStripe].check[j] = VAIL_DRAID;
				ssd->page2Trip[ssd->stripe.req[j].lpn] = ssd->stripe.nowStripe;

				ssd->stripe.req[j].state = 0;
				++j;
			}
		}

//        trans_sub_from_host_to_buffer(ssd,req,free_patchID);
        if(max){
			psub->pChangeCount = max;
		}

        ssd->trip2Page[ssd->stripe.nowStripe].allChange = 0;
        ssd->trip2Page[ssd->stripe.nowStripe].nowChange = 0;
        ssd->trip2Page[ssd->stripe.nowStripe].using = 1;
        ssd->stripe.nowStripe++;// Advance to the next stripe.
        ssd->stripe.now = 0;
        ssd->raidBaseJ++;

        if(++ssd->stripe.checkChange / 2 == 1 && ssd->stripe.checkChange % 2 == 0){
            if(++ssd->stripe.check >= (ssd->stripe.all))
                ssd->stripe.check = 0;
            ssd->stripe.checkChange = 0;
        }

    }
}

void count_ssd(struct ssd_info* ssd,int ssd_num){
    switch(ssd_num){
        case 0:
            ssd->ssd1_count++;
            break;
        case 1:
            ssd->ssd2_count++;
            break;
        case 2:
            ssd->ssd3_count++;
            break;
        case 3:
            ssd->ssd4_count++;
            break;
        default:
            abort();
    }
}

void process_new_write_sub(struct ssd_info *ssd){
    struct sub_request *new_sub,*psub,*sub;
    struct request *req;
    unsigned int mask = ~(0xffffffff<<(ssd->parameter->subpage_page));
    while(ssd->new_write_flag == 0 && ssd->new_write_sub.new_write_head != NULL) {
        new_sub = ssd->new_write_sub.new_write_head;
        ssd->stripe.req[ssd->stripe.now].lpn = new_sub->lpn;
        ssd->stripe.req[ssd->stripe.now].state = new_sub->state;
        ssd->stripe.req[ssd->stripe.now].req = new_sub->req;
        ssd->stripe.req[ssd->stripe.now].sub = new_sub;
        ssd->stripe.req[ssd->stripe.now].sub->first_write = 1;

        ssd->new_write_sub.new_write_head = ssd->new_write_sub.new_write_head->host_queue_next;
        if(ssd->new_write_sub.new_write_head == NULL){
            ssd->new_write_sub.new_write_tail = NULL;
        }

        process_host_sub_pos(ssd);
        if(ssd->process_new_write_count == 0){
            ssd->process_new_write_time = ssd->current_time;
        }

        ssd->new_write_sub.queue_length--;
        if(new_sub->req != NULL){
            new_sub->req->patch_req_response_time = ssd->current_time + 1000;
            new_sub->req->temp_time = ssd->current_time + 1000;
            new_sub->req->new_write_flag = 1;
        }

        if(new_sub->new_write_last_sub == 0){
            req = new_sub->req;
            del_sub_from_request(ssd,new_sub->req,new_sub);
            if(req->all == 0){
                req->response_time = ssd->current_time + 1000;
            }
            new_sub->req = NULL;
            if(new_sub->waiting_process_flag == 1){
                ssd->temp_count++;
                del_sub_from_waiting_queue(ssd,new_sub);
            }

        }else{
            del_last_sub_from_buffer(ssd,new_sub->first,new_sub->sub_id,new_sub);
            del_last_sub_from_buffer(ssd,new_sub->second,new_sub->sub_id,new_sub);
            if(ssd->waiting_sub_head != NULL){
                struct sub_request *process_sub = ssd->waiting_sub_head;
                ssd->temp_count++;
                struct request *process_sub_req = process_sub->req;
                unsigned int release_sector = new_sub->backup_sub_state;
                unsigned int need_sector = size(process_sub->state);
                int threshold = ssd->new_write_sub.queue_length * 0;
                if(release_sector >= need_sector && process_sub->host_queue_pos >= threshold){
                    process_sub->additional_flag = new_sub->additional_flag;
                    process_sub->first = new_sub->first;
                    process_sub->second = new_sub->second;
                    start_backup(ssd,process_sub->first,process_sub->second,process_sub);
                    del_sub_from_request(ssd,process_sub->req,process_sub);
                    process_sub->new_write_last_sub = 1;
                    process_sub->waiting_process_flag = 0;
                    ssd->waiting_sub_head = ssd->waiting_sub_head->crowded_next;
                    if(ssd->waiting_sub_head == NULL){
                        ssd->waiting_sub_tail = NULL;
                    }
                    process_sub->crowded_next = NULL;
                    if(process_sub_req->all == 0){
                        process_sub_req->begin_time = ssd->current_time;
                        process_sub_req->response_time = ssd->current_time +1000;
                    }
                }
            }
        }
        if (++ssd->stripe.now == (ssd->stripe.all - 1)) {  // Once the data positions are full, complete the stripe and prepare the next one.
            unsigned int i, j;
            while (ssd->trip2Page[ssd->stripe.nowStripe].using || ssd->stripe.nowStripe == 0 ||
                   ssd->stripe.nowStripe == ssd->stripe.allStripe) {
                if (++ssd->stripe.nowStripe == ssd->stripe.allStripe || ssd->stripe.nowStripe == 0)
                    ssd->stripe.nowStripe = 1;
            }
            ssd->trip2Page[ssd->stripe.nowStripe].PChannel = -1;
            if (ssd->channelToken % STRIPENUM) {//#define STRIPENUM 4
                ssd->channelToken = 0;
            }
            int free_patchID = -1;
            int raidID = ssd->stripe.nowStripe;
            int patch_full = 0;
            for (int k = 0; k < ssd->patchs; k++) // Find a slot for this batch of requests.
            {
                if (ssd->stripe_patchs[k].raidID == 0) {
                    free_patchID = k;
                    ssd->stripe_patchs[free_patchID].raidID = raidID;
                    ssd->stripe_patchs[free_patchID].begin_time = ssd->current_time;
                    patch_full = 1;
                    break;
                }
            }
            if (patch_full == 0) {
                printf("patchs array if full!");
            }
            ssd->stripe_patchs[free_patchID].target_change = 4;

            j = ssd->stripe.nowStripe;

            int max = 0;
            int sub_pos = 0;
            for (i = 0; i < ssd->stripe.all; ++i) {
                struct sub_request *sub;
                if (i == ssd->stripe.check) {
                    psub = creat_buffer_sub_request(ssd, ssd->stripe.checkLpn, size(mask), mask, \
                    NULL, WRITE, TARGET_LSB, ssd->stripe.nowStripe);
                    psub->sub_id = ssd->sub_ID++;

                    psub->last_sub = 0;
                    psub->completed_state = 0;
                    if (psub->location->channel % ssd->stripe.all != i) {
                        printf("sub->location->channel %d %d", psub->location->channel, i);
                        abort();
                    }
                    int psub_channel = -1;
                    psub_channel = psub->location->channel;
                    ssd->trip2Page[ssd->stripe.nowStripe].PChannel = psub->location->channel;
                    ssd->trip2Page[ssd->stripe.nowStripe].PChip = psub->location->chip;

                    ssd->stripe_patchs[free_patchID].completed_sub_flag[sub_pos] = psub->sub_id;

                    ssd->stripe_patchs[free_patchID].change_sub[sub_pos++] = psub;
                    psub->patch = free_patchID;
                    ssd->create_patch++;
                    XOR_process(ssd, 16);

                } else {
                    j %= (ssd->stripe.all - 1);
                    sub = ssd->stripe.req[j].sub;
                    if (sub ==
                        NULL) {       // The first stripe already contains one staged LPN and needs two more data pages.
                        sub = creat_buffer_sub_request(ssd, ssd->stripe.req[j].lpn, size(ssd->stripe.req[j].state),
                                                       ssd->stripe.req[j].state, \
                                req, req->operation, TARGET_LSB, ssd->stripe.nowStripe);
                    } else {
                        sub->raidNUM = ssd->stripe.nowStripe;
                        ssd->page2Trip[sub->lpn] = ssd->stripe.nowStripe;
                        if (allocate_buffer_sub_location(ssd, sub) == ERROR) {
                            free(sub->location);
                            sub->location = NULL;
                            free(sub);
                            sub = NULL;
                            abort();
                        }
                    }

                    sub->sub_id = ssd->sub_ID++;;
                    sub->last_sub = 0;
                    sub->completed_state = 0;
                    if (sub->location->channel % ssd->stripe.all != i) {
                        printf("sub->location->channel %d %d", sub->location->channel, i);
                        abort();
                    }
                    int sub_channel = -1;
                    sub_channel = sub->location->channel;

                    ssd->page2Channel[ssd->stripe.req[j].lpn] = sub->location->channel;
                    ssd->page2Chip[ssd->stripe.req[j].lpn] = sub->location->chip;
                    ssd->stripe_patchs[free_patchID].completed_sub_flag[sub_pos] = sub->sub_id;

                    ssd->stripe_patchs[free_patchID].change_sub[sub_pos++] = sub;
                    sub->patch = free_patchID;

                    ssd->trip2Page[ssd->stripe.nowStripe].lpn[j] = ssd->stripe.req[j].lpn;
                    ssd->trip2Page[ssd->stripe.nowStripe].check[j] = VAIL_DRAID;
                    ssd->page2Trip[ssd->stripe.req[j].lpn] = ssd->stripe.nowStripe;

                    ssd->stripe.req[j].state = 0;
                    ++j;
                }
            }

            trans_new_sub_to_buffer(ssd, free_patchID);

            if (max) {
                psub->pChangeCount = max;
            }

            ssd->trip2Page[ssd->stripe.nowStripe].allChange = 0;
            ssd->trip2Page[ssd->stripe.nowStripe].nowChange = 0;
            ssd->trip2Page[ssd->stripe.nowStripe].using = 1;
            ssd->stripe.nowStripe++;// Advance to the next stripe.
            ssd->stripe.now = 0;
            ssd->raidBaseJ++;

            if (++ssd->stripe.checkChange / 2 == 1 && ssd->stripe.checkChange % 2 == 0) {
                if (++ssd->stripe.check >= (ssd->stripe.all))
                    ssd->stripe.check = 0;
                ssd->stripe.checkChange = 0;
            }

            ssd->process_new_write_count++;
            if(ssd->process_new_write_count == 10){
                ssd->process_new_write_speed = (ssd->current_time +1000-ssd->process_new_write_time)/4;
                ssd->process_new_write_time = 0;
                ssd->process_new_write_count = 0;
                int a = 0;
            }
        }
    }
}

void process_host_sub_pos(struct ssd_info *ssd){
    struct sub_request *pre = ssd->new_write_sub.new_write_head;
    while(pre != NULL){
        pre->host_queue_pos--;
        pre = pre->host_queue_next;
    }
}

void update_crowded_sub_info(struct ssd_info *ssd,struct request *req){
    int current_crowded_sub = req->backup_sub_count;
    struct crowded_new_write_sub *crowded_info;
    struct crowded_new_write_sub *pre,*current;
    int flag = 0;
    if(req->crowded_sub_head == NULL){
        crowded_info = malloc(sizeof(struct crowded_new_write_sub));
        if(crowded_info == NULL){
            abort();
        }
        crowded_info->current_crowded_sub_count = current_crowded_sub;
        crowded_info->same_crowded_sub_count = 1;
        crowded_info->next_crowded_info = NULL;
        req->crowded_sub_head = crowded_info;
        req->crowded_sub_tail = crowded_info;
    }else{
        pre = req->crowded_sub_head;
        while(pre != NULL){
            if(pre->current_crowded_sub_count == req->backup_sub_count){
                pre->same_crowded_sub_count++;
                flag = 1;
                break;
            }
            pre = pre->next_crowded_info;
        }
        if(flag == 0){
            crowded_info = malloc(sizeof(struct crowded_new_write_sub));
            if(crowded_info == NULL){
                abort();
            }
            crowded_info->current_crowded_sub_count = current_crowded_sub;
            crowded_info->same_crowded_sub_count = 1;
            crowded_info->next_crowded_info = NULL;
            req->crowded_sub_tail->next_crowded_info = crowded_info;
            req->crowded_sub_tail = crowded_info;
        }
    }
}

int del_completed_crowded_sub(struct request *req,int completed_sub_count){
    struct crowded_new_write_sub *pre,*current;
    int del_sub_count;
    if(req->crowded_sub_head == NULL){
        return 0;
    }
    if(req->crowded_sub_head->current_crowded_sub_count == completed_sub_count){
        del_sub_count = req->crowded_sub_head->same_crowded_sub_count;
        pre = req->crowded_sub_head;
        req->crowded_sub_head = req->crowded_sub_head->next_crowded_info;
        if(req->crowded_sub_head == NULL){
            req->crowded_sub_tail = NULL;
        }
        free(pre);
        return del_sub_count;
    }else{
        pre = req->crowded_sub_head;
        current = pre->next_crowded_info;
        while(current != NULL){
            if(current->current_crowded_sub_count == completed_sub_count){
                del_sub_count = current->same_crowded_sub_count;
                pre->next_crowded_info = current->next_crowded_info;
                if(pre->next_crowded_info == NULL){
                    req->crowded_sub_tail = pre;
                }
                free(current);
                return del_sub_count;
            }
            pre = current;
            current = current->next_crowded_info;
        }
    }
    return 0;

}

/* Build a stripe for first writes issued through the unbuffered path. */
void creat_sub_write_request_for_raid(struct ssd_info* ssd, int lpn, unsigned int state, struct request* req, unsigned int mask){
	unsigned int i, j;
	struct request *nowreq = ssd->request_queue;
	struct sub_request *sub, *psub,*new_sub,*pre;
	int channel = -1;
	int raidid = 0;
    struct sub_request *sub1,*sub2,*sub3;

    for (i = 0; i < ssd->stripe.now; ++i) {
        if (lpn == ssd->stripe.req[i].lpn) {
            ssd->stripe.req[i].state |= state;
            ssd->stripe.req[i].sub->state |= state;
            req->MergeFlag = 1;// Mark the request as merged.
            ssd->stripe.req[i].lpnCount++;
            return;
        }
    }

    new_sub = creat_write_sub_for_new_stripe(ssd,lpn,size(state),state,req,req->operation,TARGET_LSB);
    new_sub->new_write = 1;
    new_sub->waiting_process_flag = 0;

    ssd->stripe.req[ssd->stripe.now].lpn = new_sub->lpn;
    ssd->stripe.req[ssd->stripe.now].state = new_sub->state;
    ssd->stripe.req[ssd->stripe.now].req = new_sub->req;
    ssd->stripe.req[ssd->stripe.now].sub = new_sub;
    ssd->stripe.req[ssd->stripe.now].sub->first_write = 0;

//==========================================================
    struct request *req_of_new_sub = new_sub->req;
    del_sub_from_request(ssd,new_sub->req,new_sub);
    if(ssd->backup_sub_head != NULL){
        req_of_new_sub->all++;
        req_of_new_sub->now++;
        req_of_new_sub->lastest_process_sub = new_sub;
        struct sub_request *pre = ssd->backup_sub_head;
        struct sub_request *backup_sub = NULL;
        while(pre != NULL){
            bool repetition = false;
            backup_sub = copy_sub_request(pre);
            repetition = find_repetition_backup_sub(ssd,req_of_new_sub,backup_sub);
            if(repetition == false){
                backup_sub->next_subs = req_of_new_sub->subs;
                req_of_new_sub->subs = backup_sub;
                backup_sub->req = req_of_new_sub;
                add_backup_sub_to_pop_sub(pre,backup_sub);
                backup_sub->backup_flag = 1;
                req_of_new_sub->backup_sub_count++;
                req_of_new_sub->backup_sub_total_count = req_of_new_sub->backup_sub_count;
            }else{
                free(backup_sub);
            }
            pre = pre->next_processing_back_sub;
        }
        update_crowded_sub_info(ssd,req_of_new_sub);
    }
//=========================================================

        if (++ssd->stripe.now == (ssd->stripe.all - 1)) {  // Once the data positions are full, complete the stripe and prepare the next one.
            unsigned int i, j;
            while (ssd->trip2Page[ssd->stripe.nowStripe].using || ssd->stripe.nowStripe == 0 ||
                   ssd->stripe.nowStripe == ssd->stripe.allStripe) {
                if (++ssd->stripe.nowStripe == ssd->stripe.allStripe || ssd->stripe.nowStripe == 0)
                    ssd->stripe.nowStripe = 1;
            }
            ssd->trip2Page[ssd->stripe.nowStripe].PChannel = -1;
            if (ssd->channelToken % STRIPENUM) {//#define STRIPENUM 4
    //			abort();
                ssd->channelToken = 0;
            }
            int free_patchID = -1;
            int raidID = ssd->stripe.nowStripe;
            int patch_full = 0;
            for (int k = 0; k < ssd->patchs; k++) // Find a slot for this batch of requests.
            {
                if (ssd->stripe_patchs[k].raidID == 0){
                    free_patchID = k;
                    ssd->stripe_patchs[free_patchID].raidID = raidID;
                    ssd->stripe_patchs[free_patchID].begin_time = ssd->current_time;
                    patch_full = 1;
                    break;
                }
            }
            if (patch_full == 0) {
                printf("patchs array if full!");
            }
            ssd->stripe_patchs[free_patchID].target_change = 4;

            j = ssd->stripe.nowStripe;

            int max = 0;
            int sub_pos = 0;
            for (i = 0; i < ssd->stripe.all; ++i) {
                struct sub_request *sub;
                if (i == ssd->stripe.check) {
                    psub = creat_buffer_sub_request(ssd, ssd->stripe.checkLpn, size(mask), mask, \
                    NULL, WRITE, TARGET_LSB, ssd->stripe.nowStripe);
                      psub->new_write = 1;
					  psub->parity_flag = 1;
                    psub->sub_id = ssd->sub_ID++;
                    if (psub->location->channel % ssd->stripe.all != i) {
                        printf("sub->location->channel %d %d", sub->location->channel, i);
                        abort();
                    }
                    int psub_channel = -1;
                    psub_channel = psub->location->channel;
                    ssd->trip2Page[ssd->stripe.nowStripe].PChannel = psub->location->channel;
                    ssd->trip2Page[ssd->stripe.nowStripe].PChip = psub->location->chip;

                    ssd->stripe_patchs[free_patchID].completed_sub_flag[sub_pos] = psub->sub_id;

                    ssd->stripe_patchs[free_patchID].change_sub[sub_pos++] = psub;
                    psub->patch = free_patchID;
                    ssd->create_patch++;

                    XOR_process(ssd, 16);

                } else {
                    j %= (ssd->stripe.all - 1);
                    sub = ssd->stripe.req[j].sub;
                    if (sub ==
                        NULL) {       // The first stripe already contains one staged LPN and needs two more data pages.
                        sub = creat_buffer_sub_request(ssd, ssd->stripe.req[j].lpn, size(ssd->stripe.req[j].state),
                                                       ssd->stripe.req[j].state, \
                                ssd->stripe.req[j].req, ssd->stripe.req[j].req->operation, TARGET_LSB, ssd->stripe.nowStripe);
                        del_sub_from_request(ssd,sub->req,sub);
                        sub->req = NULL;
                    }else {
                        sub->raidNUM = ssd->stripe.nowStripe;
                        ssd->page2Trip[sub->lpn] = ssd->stripe.nowStripe;
                        if (allocate_buffer_sub_location(ssd, sub) == ERROR) {
                            free(sub->location);
                            sub->location = NULL;
                            free(sub);
                            sub = NULL;
                            abort();
                        }
                    }

                    if (sub->location->channel % ssd->stripe.all != i) {
                        printf("sub->location->channel %d %d", sub->location->channel, i);
                        abort();
                    }
                    int sub_channel = -1;
                    sub_channel = sub->location->channel;

                    ssd->page2Channel[ssd->stripe.req[j].lpn] = sub->location->channel;
                    ssd->page2Chip[ssd->stripe.req[j].lpn] = sub->location->chip;
                    ssd->stripe_patchs[free_patchID].completed_sub_flag[sub_pos] = sub->sub_id;

                    ssd->stripe_patchs[free_patchID].change_sub[sub_pos++] = sub;
                    sub->patch = free_patchID;

                    ssd->trip2Page[ssd->stripe.nowStripe].lpn[j] = ssd->stripe.req[j].lpn;
                    ssd->trip2Page[ssd->stripe.nowStripe].check[j] = VAIL_DRAID;
                    ssd->page2Trip[ssd->stripe.req[j].lpn] = ssd->stripe.nowStripe;

                    ssd->stripe.req[j].state = 0;
                    ++j;
                }
            }
            trans_new_sub_to_buffer(ssd, free_patchID);

            if (max) {
                psub->pChangeCount = max;
            }

            ssd->trip2Page[ssd->stripe.nowStripe].allChange = 0;
            ssd->trip2Page[ssd->stripe.nowStripe].nowChange = 0;
            ssd->trip2Page[ssd->stripe.nowStripe].using = 1;
            ssd->stripe.nowStripe++;// Advance to the next stripe.
            ssd->stripe.now = 0;
            ssd->raidBaseJ++;

            if (++ssd->stripe.checkChange / 2 == 1 && ssd->stripe.checkChange % 2 == 0) {
                if (++ssd->stripe.check >= (ssd->stripe.all))
                    ssd->stripe.check = 0;
                ssd->stripe.checkChange = 0;
            }

            ssd->process_new_write_count++;
            if(ssd->process_new_write_count == 10){
                ssd->process_new_write_speed = (ssd->current_time +1000-ssd->process_new_write_time)/4;
                ssd->process_new_write_time = 0;
                ssd->process_new_write_count = 0;
                int a = 0;
            }
        }
//    }
}

// Create subrequests for a parity update.
void create_sub_parity(struct ssd_info *ssd, struct request *req,long long raidID){
    int changeNUM = 0;
    unsigned int mask=0;
    struct sub_request *sub, *XOR_req;

    if(ssd->parameter->subpage_page == 32){
        mask = 0xffffffff;
    }else{
        mask=~(0xffffffff<<(ssd->parameter->subpage_page));
    }

    if(ssd->trip2Page[raidID].PChannel != -1){
        for(int i = 0; i < ssd->stripe.all - 1; ++i){
            if(ssd->trip2Page[raidID].changeQueuePos[i] != 0){
                ++changeNUM;
            }
        }
        // Use read-modify-write for a small update with existing parity.
        if(ssd->trip2Page[raidID].location && changeNUM <= (ssd->stripe.all - 1) / 2){
            for (int i = 0; i < ssd->stripe.all - 1; ++i) {
                if (ssd->trip2Page[raidID].changeQueuePos[i] != 0) {
                    int lpn = ssd->trip2Page[raidID].lpn[i];
                    if(ssd->dram->map->map_entry[lpn].state)
                        sub = creat_sub_request(ssd, lpn, size(ssd->dram->map->map_entry[lpn].state), ssd->dram->map->map_entry[lpn].state, \
						req, READ, 0, raidID);
                }
            }
            int lpn = ssd->stripe.checkLpn;
            sub = creat_sub_request(ssd, lpn, size(mask), mask, \
					req, READ, 0, raidID);
        }
            // Use reconstruct-write for the remaining cases.
        else{
            for(int i = 0; i < ssd->stripe.all - 1; ++i){
                if(ssd->trip2Page[raidID].changeQueuePos[i] == 0){
                    int lpn = ssd->trip2Page[raidID].lpn[i];
                    if(ssd->dram->map->map_entry[lpn].state)
                        sub = creat_sub_request(ssd, lpn, size(ssd->dram->map->map_entry[lpn].state), ssd->dram->map->map_entry[lpn].state, \
						req, READ, 0, raidID);
                }
            }
        }
        XOR_req = creat_buffer_sub_request(ssd,ssd->stripe.checkLpn , size(mask), mask,\
						ssd->raidReq, WRITE, TARGET_LSB, raidID);
        int XOR_ssd = XOR_req->location->channel;
        insert_buffer(ssd,XOR_ssd,ssd->stripe.checkLpn,mask,\
						NULL,ssd->raidReq, XOR_req,0,0);

        XOR_process(ssd, 16);
    }

    for(int i = 0; i < ssd->stripe.all - 1; ++i){
        if(ssd->trip2Page[raidID].changeQueuePos[i] != 0){
            ssd->preSubWriteLpn[ssd->trip2Page[raidID].changeQueuePos[i] - 1] = 0;
            ssd->trip2Page[raidID].changeQueuePos[i] = 0;
        }
    }
}


// Create subrequests for a parity update.
void create_parity(struct ssd_info *ssd, struct request *req,long long raidID,int write_lpn_count){
	int changeNUM = 0,free_patchID = -1;
	unsigned int mask=0;
	struct sub_request *sub, *XOR_req,*temp_sub;
    int pos = 0;
    int sub_pos = 0;
    int crowded_sub_flag;

	if(ssd->parameter->subpage_page == 32){
		mask = 0xffffffff;
	}else{
		mask=~(0xffffffff<<(ssd->parameter->subpage_page));
	}

	if(ssd->trip2Page[raidID].PChannel != -1){
		for(int i = 0; i < ssd->stripe.all - 1; ++i){
			if(ssd->trip2Page[raidID].changeQueuePos[i] != 0){
				++changeNUM;
			}
		}

        int patch_full = 0;
        int h = ssd->patchs;
        for(int k = 0;k < ssd->patchs;k++) // Find a slot for this batch of requests.
        {
            if(ssd->stripe_patchs[k].raidID == 0)
            {
                free_patchID = k;
                ssd->stripe_patchs[free_patchID].raidID = raidID;
                ssd->stripe_patchs[free_patchID].begin_time = ssd->current_time;
                patch_full = 1;
                break;
            }
        }

        if(patch_full==0)
        {
            printf("patchs array if full!");
            abort();
        }
        int p_flag = 0;
        for (int i = 0; i < write_lpn_count; i++)
        {
            if (ssd->PreWriteSub[i].stripe == -1)
            { // Skip a pending entry that has already been handled.
                continue;
            }
            if (ssd->PreWriteSub[i].stripe == raidID) // Process staged writes belonging to this stripe.
            {
                int sub_ssd = -1;
                int sub_size = 0;
                temp_sub = creat_buffer_sub_request(ssd,ssd->PreWriteSub[i].lpn,ssd->PreWriteSub[i].sub_size,ssd->PreWriteSub[i].state,req,WRITE,0, ssd->page2Trip[ssd->PreWriteSub[i].lpn]);
                temp_sub->sub_id = ssd->sub_ID++;
//                add_sub_to_host_queue(ssd,temp_sub);
                if(temp_sub == NULL)
                {
                    abort();
                }
                ssd->stripe_patchs[free_patchID].target_change++;
                temp_sub->req->now_sub_count++;
                ssd->stripe_patchs[free_patchID].completed_sub_flag[sub_pos] = temp_sub->sub_id;
                ssd->stripe_patchs[free_patchID].change_sub[sub_pos++] = temp_sub;
                temp_sub->patch = free_patchID;
                temp_sub->first_write = 0;
                sub_ssd = temp_sub->location->channel;
                sub_size = ssd->PreWriteSub[i].sub_size;

                ssd->complete_sub_in_patch += 1;   // Count the completed entry in this batch.
                ssd->PreWriteSub[i].lpn = -1;
                ssd->PreWriteSub[i].sub_size = -1;
                ssd->PreWriteSub[i].state = -1;
                ssd->PreWriteSub[i].stripe = -1;
                p_flag = 1;

            }
        }
        if (p_flag == 0)
        {
            printf("没有找到对应条带请求\n");
        }
        if (ssd->complete_sub_in_patch == write_lpn_count) // Reset the staging state once this batch is complete.
        {
            ssd->complete_sub_in_patch = 0; // Reset the completion counter for the next batch.
            ssd->patch_complete = 0;	 // Mark the batch slot as available.
        }
        // Use read-modify-write for a small update with existing parity.
		if(ssd->trip2Page[raidID].location && changeNUM <= (ssd->stripe.all - 1) / 2){
			for (int i = 0; i < ssd->stripe.all - 1; ++i) {
				if (ssd->trip2Page[raidID].changeQueuePos[i] != 0) {
					int lpn = ssd->trip2Page[raidID].lpn[i];
					if(ssd->dram->map->map_entry[lpn].state){
						sub = creat_sub_request(ssd, lpn, size(ssd->dram->map->map_entry[lpn].state), ssd->dram->map->map_entry[lpn].state, \
						req, READ, 0, raidID);
						ssd->channel_head[sub->location->channel].read_num++;
					}
				}
            }
			int lpn = ssd->stripe.checkLpn;
			sub = creat_sub_request(ssd, lpn, size(mask), mask, \
					req, READ, 0, raidID);
			ssd->channel_head[sub->location->channel].read_num++;
		}
        // Use reconstruct-write for the remaining cases.
		else{
			for(int i = 0; i < ssd->stripe.all - 1; ++i){
				if(ssd->trip2Page[raidID].changeQueuePos[i] == 0){
					int lpn = ssd->trip2Page[raidID].lpn[i];
					if(ssd->dram->map->map_entry[lpn].state){
						sub = creat_sub_request(ssd, lpn, size(ssd->dram->map->map_entry[lpn].state), ssd->dram->map->map_entry[lpn].state, \
						req, READ, 0, raidID);
						ssd->channel_head[sub->location->channel].read_num++;
					}
				}
			}
		}
        int WOR_channel = -1;
        XOR_req = creat_buffer_sub_request(ssd, ssd->stripe.checkLpn , size(mask), mask,\
					req, WRITE, TARGET_LSB, raidID);
        XOR_req->sub_id = ssd->sub_ID++;
        ssd->stripe_patchs[free_patchID].target_change++;
        XOR_req->req->now_sub_count++;
        ssd->stripe_patchs[free_patchID].completed_sub_flag[sub_pos] = XOR_req->sub_id;
        ssd->stripe_patchs[free_patchID].change_sub[sub_pos++] = XOR_req;
        XOR_req->patch = free_patchID;
        ssd->create_patch++;
        XOR_req->first_write = 0;
        WOR_channel = XOR_req->location->channel;
		XOR_process(ssd, 16);

        trans_sub_from_host_to_buffer(ssd,free_patchID);
	}
	
	for(int i = 0; i < ssd->stripe.all - 1; ++i){
		if(ssd->trip2Page[raidID].changeQueuePos[i] != 0){
			ssd->preSubWriteLpn[ssd->trip2Page[raidID].changeQueuePos[i] - 1] = 0;
			ssd->trip2Page[raidID].changeQueuePos[i] = 0;
		}
	}
}

/* Split an unbuffered request into page subrequests. Reads use mappings seeded during
 * preprocessing. First writes build stripes, and overwrites update existing stripes. */
struct ssd_info *no_buffer_distribute(struct ssd_info *ssd)
{
	unsigned int lsn,lpn,last_lpn,first_lpn,complete_flag=0, state;
	unsigned int flag=0,flag1=1,active_region_flag=0; //to indicate the lsn is hit or not
	struct request *req=NULL;
	struct sub_request *sub=NULL,*sub_r=NULL,*update=NULL;
	struct local *loc=NULL;
	struct channel_info *p_ch=NULL;
	int i;
	
	unsigned int mask=0; 
	unsigned int offset1=0, offset2=0;
	unsigned int sub_size=0;
	unsigned int sub_state=0;
	
	if(ssd->cpu_current_state == CPU_BUSY && ssd->cpu_next_state_predict_time > ssd->current_time)
		return ssd;

	ssd->dram->current_time=ssd->current_time;
	req=ssd->request_tail;       
	lsn=req->lsn;
	lpn=req->lsn/ssd->parameter->subpage_page;
	last_lpn=(req->lsn+req->size-1)/ssd->parameter->subpage_page;
	first_lpn=req->lsn/ssd->parameter->subpage_page;

	if(req->operation==READ)        
	{		
		while(lpn<=last_lpn) 		
		{
			sub_state=(ssd->dram->map->map_entry[lpn].state&0x7fffffff);
			sub_size=size(sub_state);
            // Create a read against a previously formed stripe.
			sub=creat_sub_request(ssd,lpn % ssd->stripe.checkLpn,sub_size,sub_state,req,req->operation,0, ssd->page2Trip[lpn]);
			lpn++;
		}
	}
	else if(req->operation==WRITE)
	{
		int target_page_type;
		int random_num;
		random_num = rand()%100;
		if(random_num<ssd->parameter->turbo_mode_factor){
			target_page_type = TARGET_LSB;
			}
		else if(random_num<ssd->parameter->turbo_mode_factor_2){
			target_page_type = TARGET_CSB;
			}
		else{
			target_page_type = TARGET_MSB;
			}
		while(lpn<=last_lpn)     	
		{
			if(ssd->parameter->subpage_page == 32){
				mask = 0xffffffff;
				}
			else{
				mask=~(0xffffffff<<(ssd->parameter->subpage_page));
				}
			state=mask;
			if(lpn==first_lpn)
			{
				offset1=ssd->parameter->subpage_page-((lpn+1)*ssd->parameter->subpage_page-req->lsn);
				state=state&(0xffffffff<<offset1);
			}
			if(lpn==last_lpn)
			{
				offset2=ssd->parameter->subpage_page-((lpn+1)*ssd->parameter->subpage_page-(req->lsn+req->size));
				if(offset2 != 32){
					state=state&(~(0xffffffff<<offset2));
					}
			}
            // First writes must form a new stripe.
			if(ssd->dram->map->map_entry[lpn].state == 0 && ssd->parameter->allocation_scheme==0 && (ssd->parameter->dynamic_allocation == 2 || ssd->parameter->dynamic_allocation == 3)&&ssd->page2Trip[lpn] == 0){
				creat_sub_write_request_for_raid(ssd, lpn, state, req, mask);
                create_raid_patch(ssd,req,lpn,last_lpn,1);
			}else {// Handle an overwrite in an existing stripe.
				sub_size=size(state);
				ssd->trip2Page[ssd->page2Trip[lpn]].allChange++;// Count the changes to this stripe.
				if(ssd->trip2Page[ssd->page2Trip[lpn]].allChange == 1){
					ssd->trip2Page[ssd->page2Trip[lpn]].changeState = state;
				}else{
					ssd->trip2Page[ssd->page2Trip[lpn]].changeState |= state;
				}

                int sub_ssd = -1;
                int Merge_flag = 0;
                int lpn_count;

                for(int i = 0;i < ssd->preSubWriteNowPos;i++)   // Search the pending writes for the same logical page.
                {
                    if(lpn == ssd->PreWriteSub[i].lpn)   // Merge writes to the same LPN.
                    {
                        Merge_flag = 1;
                        ssd->PreWriteSub[i].state |= state;
                        ssd->PreWriteSub[i].sub_size = size(ssd->PreWriteSub[i].state);
                        req--;
                        break;
                    }
                }

                if(Merge_flag == 0 && lpn != ssd->stripe.checkLpn)  // Stage an unmerged data-page write.
                {
                    int full = 0;
                    for (int i = 0; i < ssd->PreWriteSubLenth; i++) // Keep this write until the stripe's parity update can be issued.
                    {
                        if (ssd->PreWriteSub[i].stripe == -1)
                        {
                            ssd->PreWriteSub[i].lpn = lpn;
                            ssd->PreWriteSub[i].sub_size = size(state);
                            ssd->PreWriteSub[i].state = state;
                            ssd->PreWriteSub[i].stripe = ssd->page2Trip[lpn];
                            full = 1;
                            break;
                        }
                    }
                    if (full == 0)
                    {
                        printf("数组溢满\n");
                    }

                    if (lpn != ssd->stripe.checkLpn)
                    {
                        int raidID = ssd->page2Trip[lpn];
                        ssd->preSubWriteLpn[ssd->preSubWriteNowPos] = lpn + 1; // Store LPN plus one so zero continues to identify a free slot.
                        for (int i = 0; i < ssd->stripe.all - 1; ++i)
                        {
                            if (ssd->trip2Page[raidID].lpn[i] == lpn)
                            {
                                ssd->trip2Page[raidID].changeQueuePos[i] = ssd->preSubWriteNowPos + 1; // Store LPN plus one so zero continues to identify a free slot.
                                break;
                            }
                        }
                        create_raid_patch(ssd,req,lpn,last_lpn,0);
                    }
                }
			}
			lpn++;
		}
	}
//    trans_sub_from_host_to_buffer(ssd,req);
	ssd->cpu_current_state = CPU_BUSY;
	ssd->cpu_next_state = CPU_IDLE;
	ssd->cpu_next_state_predict_time = ssd->current_time + 1000;
	return ssd;
}