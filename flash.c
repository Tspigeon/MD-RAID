/*****************************************************************************************************************************
This project was supported by the National Basic Research 973 Program of China under Grant No.2011CB302301
Huazhong University of Science and Technology (HUST)   Wuhan National Laboratory for Optoelectronics

File: flash.c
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

#include <stdbool.h>
#include "flash.h"
#include "ssd.h"
#include "hash.h"
#include <time.h>
//#include "layer_weight.h"
extern int index1; 
extern int index2;
extern int RRcount;
extern char aveber;

/* Choose the destination of a write subrequest. */
Status allocate_location(struct ssd_info * ssd ,struct sub_request *sub_req)
{
	struct sub_request * update=NULL;
	unsigned int channel_num=0,chip_num=0,die_num=0,plane_num=0;
	struct local *location=NULL;

	channel_num=ssd->parameter->channel_number;
	chip_num=ssd->parameter->chip_channel[0];
	die_num=ssd->parameter->die_chip;
	plane_num=ssd->parameter->plane_die;
	unsigned int full_page;
    if(ssd->parameter->subpage_page == 32){
		full_page = 0xffffffff;
	}
	else{
		full_page=~(0xffffffff<<(ssd->parameter->subpage_page));
	}
	
	if (ssd->parameter->allocation_scheme==0)  /* Dynamic placement. */
	{
		/* A partial overwrite must read any mapped sectors that the write does not supply. */
		// Check the existing mapping for a data page.
		if (sub_req->lpn != ssd->stripe.checkLpn && ssd->dram->map->map_entry[sub_req->lpn].state!=0)    
		{
            // Some valid sectors must be preserved.
			if((sub_req->state&ssd->dram->map->map_entry[sub_req->lpn].state)!=ssd->dram->map->map_entry[sub_req->lpn].state)
			{
				ssd->read_count++;
				ssd->read1++;
				ssd->update_read_count++;
                // Read the old sectors before programming the new page.
				update=(struct sub_request *)malloc(sizeof(struct sub_request));
				alloc_assert(update,"update");
				memset(update,0, sizeof(struct sub_request));

				if(update==NULL)
				{
					return ERROR;
				}
				update->location=NULL;
				update->next_node=NULL;
				update->next_subs=NULL;
				update->update=NULL;						
				location = find_location(ssd,ssd->dram->map->map_entry[sub_req->lpn].pn);
				update->location=location;
				update->begin_time = ssd->current_time;
				update->current_state = SR_WAIT;
				update->current_time=MAX_INT64;
				update->next_state = SR_R_C_A_TRANSFER;
				update->next_state_predict_time=MAX_INT64;
				update->lpn = sub_req->lpn;
				update->state=((ssd->dram->map->map_entry[sub_req->lpn].state^sub_req->state)&0x7fffffff);
				update->size=size(update->state);
				update->ppn = ssd->dram->map->map_entry[sub_req->lpn].pn;
				update->operation = READ;
                // Append the update read to the channel's read queue.
				if(1){
					if (ssd->channel_head[location->channel].subs_r_tail!=NULL)
					{
						ssd->channel_head[location->channel].subs_r_tail->next_node=update;
						ssd->channel_head[location->channel].subs_r_tail=update;
					} 
					else
					{
						ssd->channel_head[location->channel].subs_r_tail=update;
						ssd->channel_head[location->channel].subs_r_head=update;
					}
                    ssd->channel_head[location->channel].read_queue_length++;
				}
			}
		}
		/* Select the configured dynamic placement policy. */
		switch(ssd->parameter->dynamic_allocation)
		{
			case 0:
			{
				sub_req->location->channel=-1;
				sub_req->location->chip=-1;
				sub_req->location->die=-1;
				sub_req->location->plane=-1;
				sub_req->location->block=-1;
				sub_req->location->page=-1;

				if (ssd->subs_w_tail!=NULL)
				{
					ssd->subs_w_tail->next_node=sub_req;
					ssd->subs_w_tail=sub_req;
				} 
				else
				{
					ssd->subs_w_tail=sub_req;
					ssd->subs_w_head=sub_req;
				}


				if (update!=NULL)
				{
					sub_req->update=update;
				}

				break;
			}
			case 1:
			{
				sub_req->location->channel=sub_req->lpn%ssd->parameter->channel_number;
				sub_req->location->chip=-1;
				sub_req->location->die=-1;
				sub_req->location->plane=-1;
				sub_req->location->block=-1;
				sub_req->location->page=-1;

				if (update!=NULL)
				{
					sub_req->update=update;
				}

				break;
			}
			case 2:
			{
				/* Dynamic placement mode 2 assigns the write to the current channel token. */
				sub_req->location->channel = ssd->channelToken;
				sub_req->location->chip = ssd->chipToken;
				
				sub_req->location->die=-1;
				sub_req->location->plane=-1;
				sub_req->location->block=-1;
				sub_req->location->page=-1;
				if (update!=NULL)
				{
                    // Use the physical location of the update read to place the write.
					sub_req->update=update;
					sub_req->location->channel = update->location->channel;
					sub_req->location->chip = update->location->chip;
				}
                else
                {
					if(sub_req->lpn == ssd->stripe.checkLpn){
						if(ssd->trip2Page[sub_req->raidNUM].PChannel == -1){
							if(++ssd->channelToken >= ssd->parameter->channel_number){
								ssd->channelToken = 0;
								if(++ssd->chipToken >= ssd->parameter->chip_channel[0])
									ssd->chipToken = 0;
							}
							ssd->trip2Page[sub_req->raidNUM].PChannel = sub_req->location->channel;
						}else{
							sub_req->location->channel = ssd->trip2Page[sub_req->raidNUM].PChannel;
						}
					}else if(ssd->dram->map->map_entry[sub_req->lpn].state!=0) {
						location = find_location(ssd,ssd->dram->map->map_entry[sub_req->lpn].pn);
						sub_req->location->channel = location->channel;
						sub_req->location->chip = location->chip;
						free(location);
					}else{
						if(++ssd->channelToken >= ssd->parameter->channel_number){
							ssd->channelToken = 0;
							if(++ssd->chipToken >= ssd->parameter->chip_channel[0])
								ssd->chipToken = 0;
						}
					}
				}
				break;
			}
			case 3:
			{
				break;
			}
		}

	}
	else                                                                          
	{   /* Static placement. */
		switch (ssd->parameter->static_allocation)
		{
			case 0:         //no striping static allocation
			{
				sub_req->location->channel=(sub_req->lpn/(plane_num*die_num*chip_num))%channel_num;
				sub_req->location->chip=sub_req->lpn%chip_num;
				sub_req->location->die=(sub_req->lpn/chip_num)%die_num;
				sub_req->location->plane=(sub_req->lpn/(die_num*chip_num))%plane_num;
				break;
			}
			case 1:
			{
				sub_req->location->channel=sub_req->lpn%channel_num;
				sub_req->location->chip=(sub_req->lpn/channel_num)%chip_num;
				sub_req->location->die=(sub_req->lpn/(chip_num*channel_num))%die_num;
				sub_req->location->plane=(sub_req->lpn/(die_num*chip_num*channel_num))%plane_num;
							
				break;
			}
			case 2:
			{
				sub_req->location->channel=sub_req->lpn%channel_num;
				sub_req->location->chip=(sub_req->lpn/(plane_num*channel_num))%chip_num;
				sub_req->location->die=(sub_req->lpn/(plane_num*chip_num*channel_num))%die_num;
				sub_req->location->plane=(sub_req->lpn/channel_num)%plane_num;
				break;
			}
			case 3:
			{
				sub_req->location->channel=sub_req->lpn%channel_num;
				sub_req->location->chip=(sub_req->lpn/(die_num*channel_num))%chip_num;
				sub_req->location->die=(sub_req->lpn/channel_num)%die_num;
				sub_req->location->plane=(sub_req->lpn/(die_num*chip_num*channel_num))%plane_num;
				break;
			}
			case 4:  
			{
				sub_req->location->channel=sub_req->lpn%channel_num;
				sub_req->location->chip=(sub_req->lpn/(plane_num*die_num*channel_num))%chip_num;
				sub_req->location->die=(sub_req->lpn/(plane_num*channel_num))%die_num;
				sub_req->location->plane=(sub_req->lpn/channel_num)%plane_num;
							
				break;
			}
			case 5:   
			{
				sub_req->location->channel=sub_req->lpn%channel_num;
				sub_req->location->chip=(sub_req->lpn/(plane_num*die_num*channel_num))%chip_num;
				sub_req->location->die=(sub_req->lpn/channel_num)%die_num;
				sub_req->location->plane=(sub_req->lpn/(die_num*channel_num))%plane_num;
							
				break;
			}
			
			default : return ERROR;
		
		}
		if (ssd->dram->map->map_entry[sub_req->lpn].state!=0)
		{                                                                              /* Read previously mapped sectors that this partial overwrite must preserve. */
			if ((sub_req->state&ssd->dram->map->map_entry[sub_req->lpn].state)!=ssd->dram->map->map_entry[sub_req->lpn].state)  
			{
				ssd->read_count++;
				ssd->update_read_count++;
				update=(struct sub_request *)malloc(sizeof(struct sub_request));
				alloc_assert(update,"update");
				memset(update,0, sizeof(struct sub_request));
				
				if(update==NULL)
				{
					return ERROR;
				}
				update->location=NULL;
				update->next_node=NULL;
				update->next_subs=NULL;
				update->update=NULL;						
				location = find_location(ssd,ssd->dram->map->map_entry[sub_req->lpn].pn);
				update->location=location;
				update->begin_time = ssd->current_time;
				update->current_state = SR_WAIT;
				update->current_time=MAX_INT64;
				update->next_state = SR_R_C_A_TRANSFER;
				update->next_state_predict_time=MAX_INT64;
				update->lpn = sub_req->lpn;
				update->state=((ssd->dram->map->map_entry[sub_req->lpn].state^sub_req->state)&0x7fffffff);
				update->size=size(update->state);
				update->ppn = ssd->dram->map->map_entry[sub_req->lpn].pn;
				update->operation = READ;
				
				sub_req->location->channel = update->location->channel;
				sub_req->location->chip = update->location->chip;
				
				if (ssd->channel_head[location->channel].subs_r_tail!=NULL)
				{
					ssd->channel_head[location->channel].subs_r_tail->next_node=update;
					ssd->channel_head[location->channel].subs_r_tail=update;
				} 
				else
				{
					ssd->channel_head[location->channel].subs_r_tail=update;
					ssd->channel_head[location->channel].subs_r_head=update;
				}
                ssd->channel_head[location->channel].read_queue_length++;
			}

			if (update!=NULL)
			{
				sub_req->update=update;

				sub_req->state=(sub_req->state|update->state);
				sub_req->size=size(sub_req->state);
			}

 		}
	}
	if ((ssd->parameter->allocation_scheme!=0)||(ssd->parameter->dynamic_allocation!=0))
	{
        // Append the write subrequest to the channel queue.
		if (ssd->channel_head[sub_req->location->channel].subs_w_tail!=NULL)
		{
			ssd->channel_head[sub_req->location->channel].subs_w_tail->next_node=sub_req;
			ssd->channel_head[sub_req->location->channel].subs_w_tail=sub_req;
		} 
		else
		{
			ssd->channel_head[sub_req->location->channel].subs_w_tail=sub_req;
			ssd->channel_head[sub_req->location->channel].subs_w_head=sub_req;
		}
        ssd->channel_head[sub_req->location->channel].write_queue_length++;
	}
	return SUCCESS;					
}

Status allocate_buffer_sub_location(struct ssd_info * ssd ,struct sub_request *sub_req)
{
    struct sub_request * update=NULL;
    unsigned int channel_num=0,chip_num=0,die_num=0,plane_num=0;
    struct local *location=NULL;

    channel_num=ssd->parameter->channel_number;
    chip_num=ssd->parameter->chip_channel[0];
    die_num=ssd->parameter->die_chip;
    plane_num=ssd->parameter->plane_die;
    unsigned int full_page;
    if(ssd->parameter->subpage_page == 32){
        full_page = 0xffffffff;
    }
    else{
        full_page=~(0xffffffff<<(ssd->parameter->subpage_page));
    }

    if (ssd->parameter->allocation_scheme==0)  /* Dynamic placement. */
    {
        /* Read the preserved sectors before issuing a partial overwrite. */
        // Check the existing mapping for a data page.
        if (sub_req->lpn != ssd->stripe.checkLpn && ssd->dram->map->map_entry[sub_req->lpn].state!=0)
        {
            // Some valid sectors must be preserved.
            if((sub_req->state&ssd->dram->map->map_entry[sub_req->lpn].state)!=ssd->dram->map->map_entry[sub_req->lpn].state)
            {
                ssd->read_count++;
                ssd->read1++;
                ssd->update_read_count++;
                // Read the old sectors before programming the new page.
                update=(struct sub_request *)malloc(sizeof(struct sub_request));
                alloc_assert(update,"update");
                memset(update,0, sizeof(struct sub_request));

                if(update==NULL)
                {
                    return ERROR;
                }
                update->location=NULL;
                update->next_node=NULL;
                update->next_subs=NULL;
                update->update=NULL;
                location = find_location(ssd,ssd->dram->map->map_entry[sub_req->lpn].pn);
                update->location=location;
                update->begin_time = ssd->current_time;
                update->current_state = SR_WAIT;
                update->current_time=MAX_INT64;
                update->next_state = SR_R_C_A_TRANSFER;
                update->next_state_predict_time=MAX_INT64;
                update->lpn = sub_req->lpn;
                update->state=((ssd->dram->map->map_entry[sub_req->lpn].state^sub_req->state)&0x7fffffff);
                update->size=size(update->state);
                update->ppn = ssd->dram->map->map_entry[sub_req->lpn].pn;
                update->operation = READ;
                // Append the update read to the channel's read queue.
                if(1){
                    if (ssd->channel_head[location->channel].subs_r_tail!=NULL)
                    {
                        ssd->channel_head[location->channel].subs_r_tail->next_node=update;
                        ssd->channel_head[location->channel].subs_r_tail=update;
                    }
                    else
                    {
                        ssd->channel_head[location->channel].subs_r_tail=update;
                        ssd->channel_head[location->channel].subs_r_head=update;
                    }
                    ssd->channel_head[location->channel].read_queue_length++;
                }
            }
        }
        /* Select the dynamic placement policy. */
        switch(ssd->parameter->dynamic_allocation)
        {
            case 0:
            {
                sub_req->location->channel=-1;
                sub_req->location->chip=-1;
                sub_req->location->die=-1;
                sub_req->location->plane=-1;
                sub_req->location->block=-1;
                sub_req->location->page=-1;

                if (ssd->subs_w_tail!=NULL)
                {
                    ssd->subs_w_tail->next_node=sub_req;
                    ssd->subs_w_tail=sub_req;
                }
                else
                {
                    ssd->subs_w_tail=sub_req;
                    ssd->subs_w_head=sub_req;
                }

                if (update!=NULL)
                {
                    sub_req->update=update;
                }

                break;
            }
            case 1:
            {

                sub_req->location->channel=sub_req->lpn%ssd->parameter->channel_number;
                sub_req->location->chip=-1;
                sub_req->location->die=-1;
                sub_req->location->plane=-1;
                sub_req->location->block=-1;
                sub_req->location->page=-1;

                if (update!=NULL)
                {
                    sub_req->update=update;
                }

                break;
            }
            case 2:
            {
                /* Dynamic placement mode 2 assigns the write to the current channel token. */
                sub_req->location->channel = ssd->channelToken;
                sub_req->location->chip = ssd->chipToken;

                sub_req->location->die=-1;
                sub_req->location->plane=-1;
                sub_req->location->block=-1;
                sub_req->location->page=-1;
                if (update!=NULL)
                {
                    // Use the physical location of the update read to place the write.
                    sub_req->update=update;
                    sub_req->location->channel = update->location->channel;
                    sub_req->location->chip = update->location->chip;
                }
                else
                {
                    if(sub_req->lpn == ssd->stripe.checkLpn){
                        if(ssd->trip2Page[sub_req->raidNUM].PChannel == -1){
                            if(++ssd->channelToken >= ssd->parameter->channel_number){
                                ssd->channelToken = 0;
                                if(++ssd->chipToken >= ssd->parameter->chip_channel[0])
                                    ssd->chipToken = 0;
                            }
                            ssd->trip2Page[sub_req->raidNUM].PChannel = sub_req->location->channel;
                        }else{
                            sub_req->location->channel = ssd->trip2Page[sub_req->raidNUM].PChannel;
                        }
                    }
                    else if(ssd->dram->map->map_entry[sub_req->lpn].state!=0) {
                        location = find_location(ssd,ssd->dram->map->map_entry[sub_req->lpn].pn);
                        sub_req->location->channel = location->channel;
                        sub_req->location->chip = location->chip;
                        free(location);
                    }else{
                        if(++ssd->channelToken >= ssd->parameter->channel_number){
                            ssd->channelToken = 0;
                            if(++ssd->chipToken >= ssd->parameter->chip_channel[0])
                                ssd->chipToken = 0;
                        }
                    }
                }
                break;
            }
            case 3:
            {
                break;
            }
        }

    }
    else
    {   /* Static placement. */
        switch (ssd->parameter->static_allocation)
        {
            case 0:         //no striping static allocation
            {
                sub_req->location->channel=(sub_req->lpn/(plane_num*die_num*chip_num))%channel_num;
                sub_req->location->chip=sub_req->lpn%chip_num;
                sub_req->location->die=(sub_req->lpn/chip_num)%die_num;
                sub_req->location->plane=(sub_req->lpn/(die_num*chip_num))%plane_num;
                break;
            }
            case 1:
            {
                sub_req->location->channel=sub_req->lpn%channel_num;
                sub_req->location->chip=(sub_req->lpn/channel_num)%chip_num;
                sub_req->location->die=(sub_req->lpn/(chip_num*channel_num))%die_num;
                sub_req->location->plane=(sub_req->lpn/(die_num*chip_num*channel_num))%plane_num;

                break;
            }
            case 2:
            {
                sub_req->location->channel=sub_req->lpn%channel_num;
                sub_req->location->chip=(sub_req->lpn/(plane_num*channel_num))%chip_num;
                sub_req->location->die=(sub_req->lpn/(plane_num*chip_num*channel_num))%die_num;
                sub_req->location->plane=(sub_req->lpn/channel_num)%plane_num;
                break;
            }
            case 3:
            {
                sub_req->location->channel=sub_req->lpn%channel_num;
                sub_req->location->chip=(sub_req->lpn/(die_num*channel_num))%chip_num;
                sub_req->location->die=(sub_req->lpn/channel_num)%die_num;
                sub_req->location->plane=(sub_req->lpn/(die_num*chip_num*channel_num))%plane_num;
                break;
            }
            case 4:
            {
                sub_req->location->channel=sub_req->lpn%channel_num;
                sub_req->location->chip=(sub_req->lpn/(plane_num*die_num*channel_num))%chip_num;
                sub_req->location->die=(sub_req->lpn/(plane_num*channel_num))%die_num;
                sub_req->location->plane=(sub_req->lpn/channel_num)%plane_num;

                break;
            }
            case 5:
            {
                sub_req->location->channel=sub_req->lpn%channel_num;
                sub_req->location->chip=(sub_req->lpn/(plane_num*die_num*channel_num))%chip_num;
                sub_req->location->die=(sub_req->lpn/channel_num)%die_num;
                sub_req->location->plane=(sub_req->lpn/(die_num*channel_num))%plane_num;

                break;
            }

            default : return ERROR;

        }
        if (ssd->dram->map->map_entry[sub_req->lpn].state!=0)
        {                                                                              /* Read previously mapped sectors that this partial overwrite must preserve. */
            if ((sub_req->state&ssd->dram->map->map_entry[sub_req->lpn].state)!=ssd->dram->map->map_entry[sub_req->lpn].state)
            {
                ssd->read_count++;
                ssd->update_read_count++;
                update=(struct sub_request *)malloc(sizeof(struct sub_request));
                alloc_assert(update,"update");
                memset(update,0, sizeof(struct sub_request));

                if(update==NULL)
                {
                    return ERROR;
                }
                update->location=NULL;
                update->next_node=NULL;
                update->next_subs=NULL;
                update->update=NULL;
                location = find_location(ssd,ssd->dram->map->map_entry[sub_req->lpn].pn);
                update->location=location;
                update->begin_time = ssd->current_time;
                update->current_state = SR_WAIT;
                update->current_time=MAX_INT64;
                update->next_state = SR_R_C_A_TRANSFER;
                update->next_state_predict_time=MAX_INT64;
                update->lpn = sub_req->lpn;
                update->state=((ssd->dram->map->map_entry[sub_req->lpn].state^sub_req->state)&0x7fffffff);
                update->size=size(update->state);
                update->ppn = ssd->dram->map->map_entry[sub_req->lpn].pn;
                update->operation = READ;

                sub_req->location->channel = update->location->channel;
                sub_req->location->chip = update->location->chip;

                if (ssd->channel_head[location->channel].subs_r_tail!=NULL)
                {
                    ssd->channel_head[location->channel].subs_r_tail->next_node=update;
                    ssd->channel_head[location->channel].subs_r_tail=update;
                }
                else
                {
                    ssd->channel_head[location->channel].subs_r_tail=update;
                    ssd->channel_head[location->channel].subs_r_head=update;
                }
                ssd->channel_head[location->channel].read_queue_length++;
            }

            if (update!=NULL)
            {
                sub_req->update=update;

                sub_req->state=(sub_req->state|update->state);
                sub_req->size=size(sub_req->state);
            }

        }
    }
    return SUCCESS;
}


Status init_allocate_location(struct ssd_info * ssd ,struct sub_request *sub_req)
{
    struct sub_request * update=NULL;
    unsigned int channel_num=0,chip_num=0,die_num=0,plane_num=0;
    struct local *location=NULL;

    channel_num=ssd->parameter->channel_number;
    chip_num=ssd->parameter->chip_channel[0];
    die_num=ssd->parameter->die_chip;
    plane_num=ssd->parameter->plane_die;

    if (ssd->parameter->allocation_scheme==0)  /* Dynamic placement. */
    {
        /* Read the preserved sectors before issuing a partial overwrite. */

        /* Select the dynamic placement policy. */
        switch(ssd->parameter->dynamic_allocation)
        {
            case 2:
            {
                /* Dynamic placement mode 2 assigns the write to the current channel token. */
                sub_req->location->channel = ssd->channelToken;
                sub_req->location->chip = ssd->chipToken;

                sub_req->location->die=-1;
                sub_req->location->plane=-1;
                sub_req->location->block=-1;
                sub_req->location->page=-1;
                if (update!=NULL)
                {
                    // Use the physical location of the update read to place the write.
                    sub_req->update=update;
                    sub_req->location->channel = update->location->channel;
                    sub_req->location->chip = update->location->chip;
                }
                else
                {
                    if(sub_req->lpn == ssd->stripe.checkLpn){
                        if(ssd->trip2Page[sub_req->raidNUM].PChannel == -1){
                            if(++ssd->channelToken >= ssd->parameter->channel_number){
                                ssd->channelToken = 0;
                                if(++ssd->chipToken >= ssd->parameter->chip_channel[0])
                                    ssd->chipToken = 0;
                            }
                            ssd->trip2Page[sub_req->raidNUM].PChannel = sub_req->location->channel;
                        }else{
                            sub_req->location->channel = ssd->trip2Page[sub_req->raidNUM].PChannel;
                        }
                    }else if(ssd->dram->map->map_entry[sub_req->lpn].state!=0) {
                        location = find_location(ssd,ssd->dram->map->map_entry[sub_req->lpn].pn);
                        sub_req->location->channel = location->channel;
                        sub_req->location->chip = location->chip;
                        free(location);
                    }else{
                        if(++ssd->channelToken >= ssd->parameter->channel_number){
                            ssd->channelToken = 0;
                            if(++ssd->chipToken >= ssd->parameter->chip_channel[0])
                                ssd->chipToken = 0;
                        }
                    }
                }
                break;
            }
        }

    }
    return SUCCESS;
}

static void enqueue_channel_write(struct channel_info *channel, struct sub_request *sub)
{
    if (channel->subs_w_tail != NULL)
        channel->subs_w_tail->next_node = sub;
    else
        channel->subs_w_head = sub;
    channel->subs_w_tail = sub;
    channel->write_queue_length++;
}

Status add_sub2channel(struct ssd_info *ssd, struct sub_request *sub, struct request *req)
{
    if (ssd->parameter->allocation_scheme != 0 || ssd->parameter->dynamic_allocation != 0) {
        struct channel_info *channel = &ssd->channel_head[sub->location->channel];
        enqueue_channel_write(channel, sub);
        sub->channel_queue_pos = channel->write_queue_length;
    }
    return SUCCESS;
}

Status active_pop_add_sub2channel(struct ssd_info *ssd, struct sub_request *sub,
                                  struct request *req, unsigned int lpn,
                                  unsigned int state, int sub_size)
{
    if (ssd->parameter->allocation_scheme != 0 || ssd->parameter->dynamic_allocation != 0)
        enqueue_channel_write(&ssd->channel_head[sub->location->channel], sub);
    return SUCCESS;
}


Status add_sub2channel_for_raid(struct ssd_info *ssd,struct sub_request * init_sub,struct request * req,unsigned int lpn,unsigned int state,int sub_size)
{
    struct sub_request * update=NULL;
    struct local *location=NULL;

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
                    req->all--;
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
            req->all--;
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
        return -1;
    }

    sub->next_node=NULL;
    sub->next_subs=NULL;
    sub->update=NULL;
    sub->readXorFlag = 0;
    sub->target_page_type = 0;
    sub->readRaidLpn = 0;
    sub->req = req;
    // Attach the read subrequest to its parent request.
    if(req!=NULL && req->operation == READ)
    {
        sub->next_subs = req->subs;
        req->subs = sub;
    }

    // Link the subrequest at the head of its parent request's list.
    sub->next_subs = req->subs;
    req->subs = sub;
    req->now++;
    sub->ppn=0;
    sub->operation = WRITE;
    sub->current_state=SR_WAIT;
    sub->current_time=ssd->current_time;
    sub->begin_time=ssd->current_time;
    sub->write_freqently = 0;

    if (ssd->parameter->allocation_scheme==0)  /* Dynamic placement. */
    {
        // Check the existing mapping for a data page.
        if (sub->lpn != ssd->stripe.checkLpn && ssd->dram->map->map_entry[sub->lpn].state!=0) {
            // Some valid sectors must be preserved.
            if ((sub->state & ssd->dram->map->map_entry[sub->lpn].state) != ssd->dram->map->map_entry[sub->lpn].state) {
                ssd->read_count++;
                ssd->read1++;
                ssd->update_read_count++;
                // Read the old sectors before programming the new page.
                update = (struct sub_request *) malloc(sizeof(struct sub_request));
                alloc_assert(update, "update");
                memset(update, 0, sizeof(struct sub_request));

                if (update == NULL) {
                    return ERROR;
                }
                update->location = NULL;
                update->next_node = NULL;
                update->next_subs = NULL;
                update->update = NULL;
                location = find_location(ssd, ssd->dram->map->map_entry[sub->lpn].pn);
                update->location = location;
                update->begin_time = ssd->current_time;
                update->current_state = SR_WAIT;
                update->current_time = MAX_INT64;
                update->next_state = SR_R_C_A_TRANSFER;
                update->next_state_predict_time = MAX_INT64;
                update->lpn = sub->lpn;
                update->state = ((ssd->dram->map->map_entry[sub->lpn].state ^ sub->state) & 0x7fffffff);
                update->size = size(update->state);
                update->ppn = ssd->dram->map->map_entry[sub->lpn].pn;
                update->operation = READ;
                // Append the update read to the channel's read queue.
                if (1) {
                    if (ssd->channel_head[location->channel].subs_r_tail != NULL) {
                        ssd->channel_head[location->channel].subs_r_tail->next_node = update;
                        ssd->channel_head[location->channel].subs_r_tail = update;
                    } else {
                        ssd->channel_head[location->channel].subs_r_tail = update;
                        ssd->channel_head[location->channel].subs_r_head = update;
                    }
                    ssd->channel_head[location->channel].read_queue_length++;
                }
            }
        }
    }
    if ((ssd->parameter->allocation_scheme!=0)||(ssd->parameter->dynamic_allocation!=0))
    {
        // Append the write subrequest to the channel queue.
        if (ssd->channel_head[sub->location->channel].subs_w_tail!=NULL)
        {
            ssd->channel_head[sub->location->channel].subs_w_tail->next_node=sub;
            ssd->channel_head[sub->location->channel].subs_w_tail=sub;
        }
        else
        {
            ssd->channel_head[sub->location->channel].subs_w_tail=sub;
            ssd->channel_head[sub->location->channel].subs_w_head=sub;
        }
        ssd->channel_head[sub->location->channel].write_queue_length++;
    }
    return SUCCESS;
}


/* Insert a page into the write buffer, evicting LRU entries when necessary. */
struct ssd_info * insert2buffer(struct ssd_info *ssd,unsigned int lpn,int state,struct sub_request *sub,struct request *req,struct sub_request * buffer_sub,int first_write)
{
	int write_back_count,flag=0;                                                             /* Track whether a buffer entry must be written back. */
	unsigned int i,lsn,hit_flag,add_flag,sector_count,active_region_flag=0,free_sector=0;
	struct buffer_group *buffer_node=NULL,*pt,*new_node=NULL,key;
	struct sub_request *sub_req=NULL,*update=NULL,*pop_sub=NULL;

	unsigned int sub_req_state=0, sub_req_size=0,sub_req_lpn=0,sub_req_channel=0,sub_req_first=0;

	#ifdef DEBUG
	printf("enter insert2buffer,  current time:%lld, lpn:%d, state:%d,\n",ssd->current_time,lpn,state);
	#endif
	state = ~(0xffffffff<<(ssd->parameter->subpage_page));
	sector_count=size(state);                                                                /* Count the sectors requested for this page. */
	key.group=lpn;
	// buffer_node= (struct buffer_group*)avlTreeFind(ssd->dram->buffer, (TREE_NODE *)&key); /* Look up the buffer entry. */

	buffer_node= (struct buffer_group*)hash_find(ssd,ssd->dram->buffer, (HASH_NODE *)&key,buffer_sub->raidNUM,NULL);
	/* Allocate a new entry on a miss or when the matching entry represents parity. */
	if(buffer_node==NULL || buffer_node->group == ssd->stripe.checkLpn)
	{
		free_sector=ssd->dram->buffer->max_buffer_sector-ssd->dram->buffer->buffer_sector_count;  
		
		if(free_sector>=sector_count)
		{
			//ssd->dram->buffer->write_hit=ssd->dram->buffer->write_hit + size(state);
			ssd->dram->buffer->write_free++;
			flag=1;    
		}
		if(flag==0)     
		{
			write_back_count=sector_count-free_sector;
			//ssd->dram->buffer->write_miss_hit=ssd->dram->buffer->write_miss_hit + size(state);
			ssd->dram->buffer->write_miss_hit++;
			
			while(write_back_count>0)
			{
                sub_req=NULL;
                pop_sub = ssd->dram->buffer->buffer_tail->sub;
				sub_req_state=ssd->dram->buffer->buffer_tail->stored;
				sub_req_size=size(ssd->dram->buffer->buffer_tail->stored);
				sub_req_lpn=ssd->dram->buffer->buffer_tail->group;
//                sub_req_channel = ssd->dram->buffer->buffer_tail->channel;
                sub_req_first = ssd->dram->buffer->buffer_tail->first_write;
				req->all++;
				if(sub_req_first)
                {
                    if(++ssd->complete_sub_count == STRIPENUM-1)
                    {
                        XOR_process(ssd, 16);
                        ssd->complete_sub_count = 0;
                    }
				}else {
                    ssd->trip2Page[ssd->page2Trip[sub_req_lpn]].allChange++;
                    if(ssd->trip2Page[ssd->page2Trip[sub_req_lpn]].allChange == 1){
                        ssd->trip2Page[ssd->page2Trip[sub_req_lpn]].changeState = sub_req_state;
                    }else{
                        ssd->trip2Page[ssd->page2Trip[sub_req_lpn]].changeState |= sub_req_state;
                    }
				}
				/* Link the write-back to the host request when available, or to the subrequest that
				 * triggered eviction. */
				if(req!=NULL)                                             
				{
				}
				else    
				{
					sub_req->next_subs=sub->next_subs;
					sub->next_subs=sub_req;
				}
                
				/* Deduct the evicted sectors, unlink the entry from the LRU list and hash table, and
				 * free it. */
				ssd->dram->buffer->buffer_sector_count=ssd->dram->buffer->buffer_sector_count-size(sub_req_state);
				pt = ssd->dram->buffer->buffer_tail;
				//avlTreeDel(ssd->dram->buffer, (TREE_NODE *) pt);
				hash_del(ssd,ssd->dram->buffer, (HASH_NODE *) pt,pop_sub->raidNUM);
				if(ssd->dram->buffer->buffer_head->LRU_link_next == NULL){
					ssd->dram->buffer->buffer_head = NULL;
					ssd->dram->buffer->buffer_tail = NULL;
				}else{
					ssd->dram->buffer->buffer_tail=ssd->dram->buffer->buffer_tail->LRU_link_pre;
					ssd->dram->buffer->buffer_tail->LRU_link_next=NULL;
				}
				pt->LRU_link_next=NULL;
				pt->LRU_link_pre=NULL;
				//AVL_TREENODE_FREE(ssd->dram->buffer, (TREE_NODE *) pt);
				hash_node_free(ssd->dram->buffer, (HASH_NODE *) pt);
				pt = NULL;
				
				write_back_count=write_back_count-size(sub_req_state);                            /* Reduce the remaining write-back requirement by the number of evicted sectors. */
			}
		}
		
		/* Create an entry for the incoming page. */
		new_node=NULL;
		new_node=(struct buffer_group *)malloc(sizeof(struct buffer_group));
		alloc_assert(new_node,"buffer_group_node");
		memset(new_node,0, sizeof(struct buffer_group));

        new_node->first_write = first_write;
        new_node->sub = buffer_sub;
		new_node->read_count = 0;
		new_node->group=lpn;
		new_node->stored=state;
		new_node->dirty_clean=state;
		new_node->LRU_link_pre = NULL;
		new_node->LRU_link_next=ssd->dram->buffer->buffer_head;
		if(ssd->dram->buffer->buffer_head != NULL){
			ssd->dram->buffer->buffer_head->LRU_link_pre=new_node;
		}else{
			ssd->dram->buffer->buffer_tail = new_node;
		}
		ssd->dram->buffer->buffer_head=new_node;
		new_node->LRU_link_pre=NULL;
		//avlTreeAdd(ssd->dram->buffer, (TREE_NODE *) new_node);
		hash_add(ssd->dram->buffer, (HASH_NODE *) new_node);
		ssd->dram->buffer->buffer_sector_count += sector_count;
		
	}
	/* The page is already cached. Check the requested sectors individually. */
	else
	{
		ssd->dram->buffer->write_hit++;
		unsigned int unHitBit = 0;
		buffer_node->read_count = 0;
		for(i=0;i<ssd->parameter->subpage_page;i++)
		{
			/* Bit i identifies whether the request includes sector i of this page. */
			if((state>>i)%2!=0)
			{
				lsn=lpn*ssd->parameter->subpage_page+i;
				hit_flag=0;
				hit_flag=(buffer_node->stored)&(0x00000001<<i);
				
				if(hit_flag!=0)				                                          /* This sector is present in the cached page. */
				{	
					active_region_flag=1;                                             /* Mark the cached sector as a hit. */

					if(req!=NULL)
					{
						if(ssd->dram->buffer->buffer_head != buffer_node)     
						{		
							buf_node *preNode  = buffer_node->LRU_link_pre;
							if(ssd->dram->buffer->buffer_tail==buffer_node)
							{				
								ssd->dram->buffer->buffer_tail=buffer_node->LRU_link_pre;
								buffer_node->LRU_link_pre->LRU_link_next=NULL;					
							}				
							else if(buffer_node != ssd->dram->buffer->buffer_head)
							{					
								buffer_node->LRU_link_pre->LRU_link_next=buffer_node->LRU_link_next;				
								buffer_node->LRU_link_next->LRU_link_pre=buffer_node->LRU_link_pre;
							}
							if(1){
							//if(size(buffer_node->stored) >= (ssd->parameter->subpage_page - 1)){
								buffer_node->LRU_link_next=ssd->dram->buffer->buffer_head;	
								ssd->dram->buffer->buffer_head->LRU_link_pre=buffer_node;
								buffer_node->LRU_link_pre=NULL;				
								ssd->dram->buffer->buffer_head=buffer_node;
							}else{
								if(preNode == ssd->dram->buffer->buffer_head){
									buffer_node->LRU_link_next=ssd->dram->buffer->buffer_head;	
									ssd->dram->buffer->buffer_head->LRU_link_pre=buffer_node;
									buffer_node->LRU_link_pre=NULL;				
									ssd->dram->buffer->buffer_head=buffer_node;
								}else{
									buffer_node->LRU_link_pre = preNode->LRU_link_pre;
									buffer_node->LRU_link_next = preNode;

									buffer_node->LRU_link_pre->LRU_link_next = buffer_node;
									buffer_node->LRU_link_next->LRU_link_pre = buffer_node;
								}
							}
												
						}					
						//ssd->dram->buffer->write_hit++;
						req->complete_lsn_count++;                                        /* Count the sector as served from the buffer. */
					}
					else
					{
					}				
				}			
				else                 			
				{
					/* Record missing sectors, reclaim space if necessary, and merge the new sectors into
					 * the cached page. */
					unHitBit |= (0x00000001 << i);
					//ssd->dram->buffer->write_miss_hit++;
					
					if(ssd->dram->buffer->buffer_sector_count>=ssd->dram->buffer->max_buffer_sector)
					{
						if (buffer_node==ssd->dram->buffer->buffer_tail)                  /* Keep the incoming page in the buffer while selecting a victim. */
						{
							pt = ssd->dram->buffer->buffer_tail->LRU_link_pre;
							ssd->dram->buffer->buffer_tail->LRU_link_pre=pt->LRU_link_pre;
							ssd->dram->buffer->buffer_tail->LRU_link_pre->LRU_link_next=ssd->dram->buffer->buffer_tail;
							ssd->dram->buffer->buffer_tail->LRU_link_next=pt;
							pt->LRU_link_next=NULL;
							pt->LRU_link_pre=ssd->dram->buffer->buffer_tail;
							ssd->dram->buffer->buffer_tail=pt;
							
						}
						sub_req=NULL;
                        struct sub_request *sub = ssd->dram->buffer->buffer_tail->sub;
						sub_req_state=ssd->dram->buffer->buffer_tail->stored; 
						sub_req_size=size(ssd->dram->buffer->buffer_tail->stored);
						sub_req_lpn=ssd->dram->buffer->buffer_tail->group;
                        sub_req_channel=ssd->dram->buffer->buffer_tail->channel;
						req->all++;
						if(ssd->dram->map->map_entry[sub_req_lpn].state == 0 && ssd->parameter->allocation_scheme==0 && ssd->parameter->dynamic_allocation == 2){
							creat_sub_write_request_for_raid(ssd,sub_req_lpn, sub_req_state, req, ~(0xffffffff<<(ssd->parameter->subpage_page)));
						}else {
							
							ssd->trip2Page[ssd->page2Trip[sub_req_lpn]].allChange++;
							
							if(ssd->trip2Page[ssd->page2Trip[sub_req_lpn]].allChange == 1){
								ssd->trip2Page[ssd->page2Trip[sub_req_lpn]].changeState = sub_req_state;
							}else{
								ssd->trip2Page[ssd->page2Trip[sub_req_lpn]].changeState |= sub_req_state;
							}
							
							sub_req=creat_sub_request(ssd,sub_req_lpn,sub_req_size,sub_req_state,req,WRITE,0, ssd->page2Trip[sub_req_lpn]);
						}
						if(req!=NULL)           
						{
							
						}
						else if(req==NULL)   
						{
							sub_req->next_subs=sub->next_subs;
							sub->next_subs=sub_req;
						}

						ssd->dram->buffer->buffer_sector_count=ssd->dram->buffer->buffer_sector_count-size(sub_req_state);
						pt = ssd->dram->buffer->buffer_tail;	
						//avlTreeDel(ssd->dram->buffer, (TREE_NODE *) pt);
						hash_del(ssd,ssd->dram->buffer, (HASH_NODE *) pt,sub->raidNUM);
							
						/************************************************************************/
						/* Unlink the evicted page from the buffer. */
						/* Release its entry after scheduling the write-back. */
						/************************************************************************/
						if(ssd->dram->buffer->buffer_head->LRU_link_next == NULL)
						{
							ssd->dram->buffer->buffer_head = NULL;
							ssd->dram->buffer->buffer_tail = NULL;
						}else{
							ssd->dram->buffer->buffer_tail=ssd->dram->buffer->buffer_tail->LRU_link_pre;
							ssd->dram->buffer->buffer_tail->LRU_link_next=NULL;
						}
						pt->LRU_link_next=NULL;
						pt->LRU_link_pre=NULL;
						//AVL_TREENODE_FREE(ssd->dram->buffer, (TREE_NODE *) pt);
						hash_node_free(ssd->dram->buffer, (HASH_NODE *) pt);
						ssd->dram->buffer->write_miss_hit++;
						pt = NULL;	
					}

					                                                                     /* Add this sector to the resident-sector mask. */
					add_flag=0x00000001<<(lsn%ssd->parameter->subpage_page);
					
					if(ssd->dram->buffer->buffer_head!=buffer_node)                      /* Move the updated entry to the head of the LRU list. */
					{				
						buf_node *preNode  = buffer_node->LRU_link_pre;
						if(ssd->dram->buffer->buffer_tail==buffer_node)
						{				
							ssd->dram->buffer->buffer_tail=buffer_node->LRU_link_pre;
							buffer_node->LRU_link_pre->LRU_link_next=NULL;					
						}				
						else if(buffer_node != ssd->dram->buffer->buffer_head)
						{					
							buffer_node->LRU_link_pre->LRU_link_next=buffer_node->LRU_link_next;				
							buffer_node->LRU_link_next->LRU_link_pre=buffer_node->LRU_link_pre;
						}
						if(1){
						//if(size(buffer_node->stored) >= (ssd->parameter->subpage_page - 1)){
							buffer_node->LRU_link_next=ssd->dram->buffer->buffer_head;	
							ssd->dram->buffer->buffer_head->LRU_link_pre=buffer_node;
							buffer_node->LRU_link_pre=NULL;				
							ssd->dram->buffer->buffer_head=buffer_node;
						}else{
							if(preNode == ssd->dram->buffer->buffer_head){
								buffer_node->LRU_link_next=ssd->dram->buffer->buffer_head;	
								ssd->dram->buffer->buffer_head->LRU_link_pre=buffer_node;
								buffer_node->LRU_link_pre=NULL;				
								ssd->dram->buffer->buffer_head=buffer_node;
							}else{
								buffer_node->LRU_link_pre = preNode->LRU_link_pre;
								buffer_node->LRU_link_next = preNode;

								buffer_node->LRU_link_pre->LRU_link_next = buffer_node;
								buffer_node->LRU_link_next->LRU_link_pre = buffer_node;
							}
						}						
					}					
					buffer_node->stored=buffer_node->stored|add_flag;		
					buffer_node->dirty_clean=buffer_node->dirty_clean|add_flag;	
					ssd->dram->buffer->buffer_sector_count++;
				}			

			}
		}
		
		
	}

	return ssd;
}

static tHash *member_buffer(struct dram_info *dram, int member)
{
    switch (member) {
    case 0: return dram->SSD1_buffer;
    case 1: return dram->SSD2_buffer;
    case 2: return dram->SSD3_buffer;
    case 3: return dram->SSD4_buffer;
    default: return NULL;
    }
}

void active_pop(struct ssd_info *ssd, int ssd_buffer_num, struct request *req, int count_flag)
{
    tHash *buffer = member_buffer(ssd->dram, ssd_buffer_num);
    if (buffer == NULL) {
        printf("active pop failure!\n");
        return;
    }
    if (buffer->extra_buffer == 0 || buffer->buffer_tail == NULL)
        return;

    struct buffer_group *entry = buffer->buffer_tail;
    struct sub_request *sub = entry->sub;
    unsigned int state = entry->stored;
    unsigned int sectors = size(state);
    unsigned int lpn = entry->group;

    sub->pop_patch = -2;
    sub->req = NULL;
    sub->next_subs = NULL;
    if (!entry->first_write) {
        struct RaidInfo *stripe = &ssd->trip2Page[ssd->page2Trip[lpn]];
        stripe->allChange++;
        if (stripe->allChange == 1)
            stripe->changeState = state;
        else
            stripe->changeState |= state;
    }
    active_pop_add_sub2channel(ssd, sub, req, lpn, state, sectors);

    if (buffer->extra_buffer > 0) {
        if (size(state) <= buffer->extra_buffer) {
            buffer->backup_sector_count -= size(state);
            buffer->extra_buffer -= size(state);
        } else {
            buffer->backup_sector_count -= buffer->extra_buffer;
            buffer->buffer_sector_count -= size(state) - buffer->extra_buffer;
            buffer->extra_buffer = 0;
        }
    } else {
        buffer->buffer_sector_count -= size(state);
    }

    hash_del(ssd, buffer, (HASH_NODE *)entry, sub->raidNUM);
    if (buffer->buffer_head->LRU_link_next == NULL) {
        buffer->buffer_head = NULL;
        buffer->buffer_tail = NULL;
    } else {
        buffer->buffer_tail = entry->LRU_link_pre;
        buffer->buffer_tail->LRU_link_next = NULL;
    }
    entry->LRU_link_next = NULL;
    entry->LRU_link_pre = NULL;
    hash_node_free(buffer, (HASH_NODE *)entry);
}

void copy_last_sub_to_channel(struct ssd_info *ssd,struct sub_request *copy_sub,int channel_num){
    if(ssd->channel_head[channel_num].copy_queue_head == NULL){
        ssd->channel_head[channel_num].copy_queue_head = copy_sub;
        ssd->channel_head[channel_num].copy_queue_tail = copy_sub;
    }else{
        ssd->channel_head[channel_num].copy_queue_tail->next_subs = copy_sub;
        ssd->channel_head[channel_num].copy_queue_tail = copy_sub;
    }
    ssd->channel_head[channel_num].write_queue_length++;
}

void del_copy_sub_from_channel(struct ssd_info *ssd,struct sub_request *last_sub,int channel_num){
    int find_flag = 0;
    int sub_ID = last_sub->sub_id;
    struct sub_request *del_sub,*pre;
    del_sub = ssd->channel_head[channel_num].copy_queue_head;
    if(del_sub->sub_id == last_sub->sub_id){
        ssd->channel_head[channel_num].copy_queue_head = ssd->channel_head[channel_num].copy_queue_head->next_subs;
        if(ssd->channel_head[channel_num].copy_queue_head == NULL){
            ssd->channel_head[channel_num].copy_queue_tail = NULL;
        }
    }else{
        pre = ssd->channel_head[channel_num].copy_queue_head;
        del_sub = ssd->channel_head[channel_num].copy_queue_head->next_subs;
        while(del_sub != NULL){
            if(del_sub->sub_id == last_sub->sub_id){
                pre->next_subs = del_sub->next_subs;
                if(pre->next_subs == NULL){
                    ssd->channel_head[channel_num].copy_queue_tail = pre;
                }
                find_flag = 1;
            }
            pre = del_sub;
            del_sub = del_sub->next_subs;
        }
        if(find_flag == 0){
            printf("not find last_sub_copy in copy_channel_queue\n");
            abort();
        }
    }
    ssd->channel_head[channel_num].write_queue_length--;
}

unsigned int compute_free_sector(struct ssd_info *ssd, int ssd_num)
{
    const tHash *buffer = member_buffer(ssd->dram, ssd_num);
    if (buffer == NULL)
        abort();

    unsigned int free_sectors = buffer->max_buffer_sector - buffer->buffer_sector_count;
    unsigned int free_backup = buffer->backup_capacity - buffer->additional_capacity;
    return free_sectors < free_backup ? free_sectors : free_backup;
}

double findMin(double arr[], int size) {
    if (size <= 0) {
        return 0;  // An empty input has a minimum of zero by convention.
    }

    double min = arr[0];
    for (int i = 1; i < size; i++) {
        if (arr[i] < min) {
            min = arr[i];
        }
    }
    return min;
}

int getTenthsDigit(double num) {
    // Shift the tenths digit into the units position.
    double shifted = num * 10;
    // Discard the sign and truncate the fractional part.
    int integerPart = (int)(shifted >= 0 ? shifted : -shifted);
    // Return the units digit.
    return integerPart % 10;
}

double set_threshold(struct ssd_info *ssd){
    int total_count = 0;
    double free_sector_ratio[4] = {0};
    double min_ratio = 0;
    int TenthsDigit = 0;
    double threshold = 0;
    double ssd1_ratio = (double)ssd->dram->SSD1_buffer->backup_sector_count/ssd->dram->SSD1_buffer->backup_capacity;
    double ssd2_ratio = (double)ssd->dram->SSD2_buffer->backup_sector_count/ssd->dram->SSD2_buffer->backup_capacity;
    double ssd3_ratio = (double)ssd->dram->SSD3_buffer->backup_sector_count/ssd->dram->SSD3_buffer->backup_capacity;
    double ssd4_ratio = (double)ssd->dram->SSD4_buffer->backup_sector_count/ssd->dram->SSD4_buffer->backup_capacity;

    free_sector_ratio[0] = 1-ssd1_ratio;
    free_sector_ratio[1] = 1-ssd2_ratio;
    free_sector_ratio[2] = 1-ssd3_ratio;
    free_sector_ratio[3] = 1-ssd4_ratio;

    min_ratio = findMin(free_sector_ratio,STRIPENUM);

    TenthsDigit = getTenthsDigit(min_ratio);
    if(TenthsDigit > 8  || TenthsDigit == 0){
        threshold = (TenthsDigit) * 0.1;
        return threshold;
    }else{
        return 1;
    }

}

static void record_backup_peak(struct ssd_info *ssd, int member, const tHash *buffer)
{
    long *peaks[] = { &ssd->max_ssd1, &ssd->max_ssd2, &ssd->max_ssd3, &ssd->max_ssd4 };
    if (buffer->backup_sector_count > *peaks[member])
        *peaks[member] = buffer->backup_sector_count;
}

void add_last_sub_to_buffer(struct ssd_info *ssd, int ssd_buffer_num,
                            struct sub_request *last_sub, int count_flag)
{
    int sectors = size(last_sub->state);
    tHash *buffer = member_buffer(ssd->dram, ssd_buffer_num);
    if (buffer == NULL) {
        printf("ssd_buffer do not match!");
        abort();
    }

    unsigned int reserved = buffer->backup_capacity - buffer->backup_sector_count;
    if (reserved >= sectors) {
        ssd->dram->buffer->write_free++;
        last_sub->additional_flag = 0;
    } else if (compute_free_sector(ssd, ssd_buffer_num) >= sectors) {
        last_sub->additional_flag = 1;
    } else {
        abort();
    }

    if (buffer->temp_buffer_head == NULL)
        buffer->temp_buffer_head = last_sub;
    else
        buffer->temp_buffer_tail->next_subs = last_sub;
    buffer->temp_buffer_tail = last_sub;

    if (last_sub->additional_flag == 1) {
        buffer->buffer_sector_count += sectors;
        buffer->additional_capacity += sectors;
    } else {
        buffer->backup_sector_count += sectors;
    }
    record_backup_peak(ssd, ssd_buffer_num, buffer);
}

void del_last_sub_from_buffer(struct ssd_info *ssd, int ssd_buffer_num,
                              unsigned int last_sub_id, struct sub_request *last_sub)
{
    tHash *buffer = member_buffer(ssd->dram, ssd_buffer_num);
    if (buffer == NULL) {
        printf("ssd_buffer do not match!");
        abort();
    }

    struct sub_request *previous = NULL;
    struct sub_request *entry = buffer->temp_buffer_head;
    while (entry->sub_id != last_sub_id) {
        previous = entry;
        entry = entry->next_subs;
        if (entry == NULL) {
            /* The fourth member historically reports buffer1 in this diagnostic. */
            const char *errors[] = { "not find last_sub in buffer1\n", "not find last_sub in buffer2\n",
                                     "not find last_sub in buffer3\n", "not find last_sub in buffer1\n" };
            printf("%s", errors[ssd_buffer_num]);
            abort();
        }
    }

    if (previous == NULL)
        buffer->temp_buffer_head = entry->next_subs;
    else
        previous->next_subs = entry->next_subs;
    if (entry->next_subs == NULL)
        buffer->temp_buffer_tail = previous;

    int sectors = size(entry->state);
    last_sub->backup_sub_state = sectors;
    if (entry->additional_flag == 1) {
        buffer->buffer_sector_count -= sectors;
        buffer->additional_capacity -= sectors;
    } else {
        buffer->backup_sector_count -= sectors;
    }
    free(entry);
}

void del_temp_sub(struct ssd_info *ssd,struct sub_request *sub){
    struct sub_request *current_sub = ssd->temp_new_sub.new_write_head;
    struct sub_request *pre;
    if(current_sub != NULL){
        if(sub == current_sub){
            ssd->temp_new_sub.new_write_head = ssd->temp_new_sub.new_write_head->host_queue_next;
            if(ssd->temp_new_sub.new_write_head == NULL){
                ssd->temp_new_sub.new_write_tail = NULL;
            }
            ssd->temp_new_sub.queue_length--;
        }else{
            pre = ssd->temp_new_sub.new_write_head;
            current_sub = ssd->temp_new_sub.new_write_head->host_queue_next;
            while(current_sub) {
                if(sub == current_sub){
                    pre->host_queue_next = current_sub->host_queue_next;
                    current_sub->host_queue_next = NULL;
                    break;
                }
                pre = current_sub;
                current_sub = current_sub->host_queue_next;
            }
            ssd->temp_new_sub.queue_length--;
            if(current_sub == NULL){
                abort();
            }
            if(ssd->temp_new_sub.queue_length <0){
                int a = 0;
            }
        }

    }
}

void del_sub_from_waiting_queue(struct ssd_info *ssd,struct sub_request *sub){
    struct sub_request *pre,*current;
    int find_flag = 0;
    if(sub == ssd->waiting_sub_head){
        ssd->waiting_sub_head = ssd->waiting_sub_head->crowded_next;
        if(ssd->waiting_sub_head == NULL){
            ssd->waiting_sub_tail = NULL;
        }
//        sub->crowded_next = NULL;
    }else{
        pre = ssd->waiting_sub_head;
        current = ssd->waiting_sub_head->crowded_next;
        while(current != NULL){
            if(current == sub){
                pre->crowded_next = sub->crowded_next;
//                sub->crowded_next = NULL;
                if(pre->crowded_next == NULL){
                    ssd->waiting_sub_tail = pre;
                }
                find_flag = 1;
                break;
            }
            pre = current;
            current = current->crowded_next;
        }
        if(find_flag == 0){
            abort();
        }
        sub->crowded_next = NULL;
    }

}

void del_sub_from_request(struct ssd_info *ssd,struct request *req,struct sub_request *sub){
    struct sub_request *pre,*current;
    int find_flag = 0;
    if(sub == req->subs){
        req->subs = req->subs->next_subs;
        sub->next_subs = NULL;
    }else{
        pre = req->subs;
        current = req->subs->next_subs;
        while(current != NULL){
            if(current == sub){
                pre->next_subs = current->next_subs;
                current->next_subs = NULL;
                find_flag = 1;
                break;
            }
            pre = current;
            current = current->next_subs;
        }
        if(find_flag == 0){
            printf("not find sub in req\n");
            abort();
        }
    }
    sub->req = NULL;
    req->all--;
    req->now--;
}

bool find_repetition_backup_sub(struct ssd_info *ssd,struct request *req,struct sub_request *backup_sub){
    struct sub_request *pre = req->subs;
    int parity_flag = 0;
    if(backup_sub->lpn == ssd->stripe.checkLpn){
        parity_flag = 1;
    }
    while(pre != NULL){
        if(parity_flag == 1){
            if(pre->lpn == ssd->stripe.checkLpn && backup_sub->raidNUM == pre->raidNUM){
                return true;
            }else{
                pre = pre->next_subs;
            }
        }else{
            if(pre->lpn == backup_sub->lpn && pre->backup_flag == 1){
                return true;
            }else{
                pre = pre->next_subs;
            }
        }
    }
    return false;
}

struct sub_request * copy_sub_request(struct sub_request * sub){
    struct sub_request * copy_sub;
    if(sub != NULL){
        copy_sub = malloc(sizeof(struct sub_request));
        if(copy_sub == NULL){
            printf("copy_sub is NULL!\n");
            abort();
        }
        copy_sub->location = malloc(sizeof(struct local));
        if(copy_sub->location == NULL){
            printf("copy_sub->location is NULL!\n");
            abort();
        }
        copy_sub->location = NULL;
        copy_sub->next_subs = NULL;
        copy_sub->lpn = sub->lpn;
        copy_sub->ppn = sub->ppn;
        copy_sub->operation = sub->operation;
        copy_sub->size = sub->size;
        copy_sub->state = sub->state;
        copy_sub->raidNUM = sub->raidNUM;
        copy_sub->first_write = sub->first_write;
        copy_sub->patch = sub->patch;
        copy_sub->completed_state = sub->completed_state;
        copy_sub->sub_id = sub->sub_id;
        copy_sub->current_state = sub->current_state;
        copy_sub->complete_time = sub->complete_time;
        copy_sub->next_backup_sub = NULL;
        copy_sub->next_state = sub->next_state;
        copy_sub->update = NULL;
        copy_sub->backup_sub = NULL;
        copy_sub->prototype_sub = sub;

        return copy_sub;
    }
    return NULL;
}

void update_process_time(struct ssd_info *ssd,struct sub_request *sub){
    int ssd_num = sub->location->channel;
    switch (ssd_num) {
        case 0:
            if(sub->complete_time > ssd->ssd1_process_time_end){
                ssd->ssd1_process_time_end += sub->complete_time - ssd->current_time;
            }
            ssd->ssd1_process_count++;
            break;
        case 1:
            if(sub->complete_time > ssd->ssd2_process_time_end){
                ssd->ssd2_process_time_end += sub->complete_time - ssd->current_time;
            }
            ssd->ssd2_process_count++;
            break;
        case 2:
            if(sub->complete_time > ssd->ssd3_process_time_end){
                ssd->ssd3_process_time_end += sub->complete_time - ssd->current_time;
            }
            ssd->ssd3_process_count++;
            break;
        case 3:
            if(sub->complete_time > ssd->ssd4_process_time_end){
                ssd->ssd4_process_time_end = sub->complete_time - ssd->current_time;
            }
            ssd->ssd4_process_count++;
            break;
        default:
            abort();
    }
}

void update_backup_sub(struct ssd_info *ssd,struct sub_request *sub){
    struct sub_request *pre = sub->next_backup_sub;
    while(pre != NULL){
        pre->begin_time = sub->begin_time;
        pre->complete_time = sub->complete_time;
        pre->current_state = sub->current_state;
        pre->next_state = sub->next_state;
        pre->predict_time = sub->predict_time;
        if(pre->complete_time > pre->req->last_sub_complete_time){
            pre->req->last_sub_complete_time = pre->complete_time;
        }
        if(pre->req != NULL){
            pre->req->backup_sub_count--;
            int complete_sub_count = pre->req->backup_sub_total_count-pre->req->backup_sub_count;
            int waiting_process_sub = del_completed_crowded_sub(pre->req,complete_sub_count);
            if(waiting_process_sub != 0){
                pre->req->all -= waiting_process_sub;
                pre->req->now -= waiting_process_sub;
                if(pre->req->all < 0){
                    abort();
                }
            }
        }
        pre = pre->next_backup_sub;
    }
}

void update_patch_info(struct ssd_info * ssd,int patchID){
    ssd->stripe_patchs[patchID].current_change++;
    if(ssd->stripe_patchs[patchID].current_change == ssd->stripe_patchs[patchID].target_change){
        for(int i = 0;i < STRIPENUM;i++)
        {
            if(ssd->stripe_patchs[patchID].change_sub[i] != NULL)
            {
                ssd->stripe_patchs[patchID].change_sub[i] = NULL;
                ssd->stripe_patchs[patchID].completed_sub_flag[i] = -1;;
            }
        }
        ssd->stripe_patchs[patchID].raidID = 0;
        ssd->stripe_patchs[patchID].current_change = 0;
        ssd->stripe_patchs[patchID].target_change = 0;
        ssd->stripe_patchs[patchID].begin_time = 0;
        ssd->stripe_patchs[patchID].temp_store_ssd1 = -1;
        ssd->stripe_patchs[patchID].temp_store_ssd2 = -1;
        ssd->stripe_patchs[patchID].last_sub = NULL;
        ssd->stripe_patchs[patchID].copy_sub = NULL;
        ssd->stripe_patchs[patchID].last_sub_id = -1;
        ssd->complete_patch++;

    }
}

bool is_enough_for_last_sub_to_buffer(struct ssd_info *ssd, int ssd_buffer_num,
                                      struct sub_request *last_sub)
{
    const tHash *buffer = member_buffer(ssd->dram, ssd_buffer_num);
    if (buffer == NULL)
        return false;

    unsigned int reserved = buffer->backup_capacity - buffer->backup_sector_count;
    record_backup_peak(ssd, ssd_buffer_num, buffer);
    return reserved >= size(last_sub->state);
}

bool is_enough_for_last_sub(struct ssd_info *ssd, int ssd_buffer_num, struct sub_request *last_sub)
{
    if (ssd_buffer_num < 0 || ssd_buffer_num > 3)
        return false;
    unsigned int free_sectors = compute_free_sector(ssd, ssd_buffer_num);
    return free_sectors >= size(last_sub->state);
}



struct MinTwoIndices find_Two_Max_Buffer(struct ssd_info* ssd, int size) {
    struct MinTwoIndices result = {-1, -1}; // Initialize both result indices to -1.

    // Calculate free sectors for each member buffer.
    ssd->dram->buffer_free_sectors[0].free_sector =
            ssd->dram->SSD1_buffer->max_buffer_sector - ssd->dram->SSD1_buffer->buffer_sector_count;
    ssd->dram->buffer_free_sectors[1].free_sector =
            ssd->dram->SSD2_buffer->max_buffer_sector - ssd->dram->SSD2_buffer->buffer_sector_count;
    ssd->dram->buffer_free_sectors[2].free_sector =
            ssd->dram->SSD3_buffer->max_buffer_sector - ssd->dram->SSD3_buffer->buffer_sector_count;
    ssd->dram->buffer_free_sectors[3].free_sector =
            ssd->dram->SSD4_buffer->max_buffer_sector - ssd->dram->SSD4_buffer->buffer_sector_count;

    // Validate the buffer array and its length.
    if (size <= 1 || !ssd || !ssd->dram || !ssd->dram->buffer_free_sectors) {
        return result; // Return the sentinel indices for invalid input.
    }

    int max1 = -1; // Index of the largest value.
    int max2 = -1; // Index of the second-largest value.

    // Find the index with the most free sectors.
    for (int i = 0; i < size; i++) {
        if (max1 == -1 ||
            ssd->dram->buffer_free_sectors[i].free_sector >
            ssd->dram->buffer_free_sectors[max1].free_sector) {
            max1 = i;
        }
    }

    // Find the runner-up among the remaining entries.
    for (int i = 0; i < size; i++) {
        if (i == max1) continue; // Skip the index already selected.
        if (max2 == -1 ||
            ssd->dram->buffer_free_sectors[i].free_sector >
            ssd->dram->buffer_free_sectors[max2].free_sector) {
            max2 = i;
        }
    }

    // Store the selected indices in the result.
    if (max1 == -1 || max2 == -1) {
        result.first = -1;
        result.second = -1;
    } else {
        result.first = max1;
        result.second = max2;
        // Order the result by decreasing free-sector count.
        if (ssd->dram->buffer_free_sectors[max1].free_sector <
            ssd->dram->buffer_free_sectors[max2].free_sector) {
            result.first = max2;
            result.second = max1;
        }
    }

    return result;
}

struct MinTwoIndices find_Free_Buffer(struct ssd_info* ssd, int size, int excludeIndex) {
    struct MinTwoIndices result = {-1, -1}; // Initialize both result indices to -1.

    // Calculate free sectors for each member buffer.
    ssd->dram->buffer_free_sectors[0].free_sector =
            ssd->dram->SSD1_buffer->max_buffer_sector - ssd->dram->SSD1_buffer->buffer_sector_count;
    ssd->dram->buffer_free_sectors[1].free_sector =
            ssd->dram->SSD2_buffer->max_buffer_sector - ssd->dram->SSD2_buffer->buffer_sector_count;
    ssd->dram->buffer_free_sectors[2].free_sector =
            ssd->dram->SSD3_buffer->max_buffer_sector - ssd->dram->SSD3_buffer->buffer_sector_count;
    ssd->dram->buffer_free_sectors[3].free_sector =
            ssd->dram->SSD4_buffer->max_buffer_sector - ssd->dram->SSD4_buffer->buffer_sector_count;

    int max1 = -1; // Index of the largest value.
    int max2 = -1; // Index of the second-largest value.

    // Find the index with the most free sectors.
    for (int i = 0; i < size; i++) {
        if (i == excludeIndex) continue; // Skip the excluded index.
        if (max1 == -1 ||
            ssd->dram->buffer_free_sectors[i].free_sector >
            ssd->dram->buffer_free_sectors[max1].free_sector) {
            max1 = i;
        }
    }

    // Find the runner-up among the remaining entries.
    for (int i = 0; i < size; i++) {
        if (i == excludeIndex || i == max1) continue; // Skip both the excluded index and the first selection.
        if (max2 == -1 ||
            ssd->dram->buffer_free_sectors[i].free_sector >
            ssd->dram->buffer_free_sectors[max2].free_sector) {
            max2 = i;
        }
    }

    // Store the selected indices in the result.
    if (max1 == -1 || max2 == -1) {
        result.first = -1;
        result.second = -1;
    } else {
        result.first = max1;
        result.second = max2;
        // Order the result by decreasing free-sector count.
        if (ssd->dram->buffer_free_sectors[max1].free_sector <
            ssd->dram->buffer_free_sectors[max2].free_sector) {
            result.first = max2;
            result.second = max1;
        }
    }

    return result;
}

void findTwoMaxIndices(double arr[], int size, int* min1Index, int* min2Index) {
    // Check that the array has at least two elements.
    if (size < 2) {
        *min1Index = -1;
        *min2Index = -1;
        return;
    }

    // Initialize the indices of the two smallest values.
    *min1Index = 0;
    *min2Index = 1;
    if (arr[1] > arr[0]) {
        *min1Index = 1;
        *min2Index = 0;
    }

    // Scan the remaining values and update both indices.
    for (int i = 2; i < size; i++) {
        if (arr[i] > arr[*min1Index]) {
            *min2Index = *min1Index;
            *min1Index = i;
        } else if (arr[i] >= arr[*min2Index] && i != *min1Index) {
            *min2Index = i;
        }
    }
}

struct MinTwoIndices find_Two_Free_Buffer(struct ssd_info* ssd, int size, int excludeIndex) {
    struct MinTwoIndices result = {-1, -1}; // Initialize both result indices to -1.

    // Calculate free sectors for each member buffer.
    ssd->dram->buffer_free_sectors[0].free_sector =
            ssd->dram->SSD1_buffer->backup_capacity - ssd->dram->SSD1_buffer->backup_sector_count;
    ssd->dram->buffer_free_sectors[1].free_sector =
            ssd->dram->SSD2_buffer->backup_capacity - ssd->dram->SSD2_buffer->backup_sector_count;
    ssd->dram->buffer_free_sectors[2].free_sector =
            ssd->dram->SSD3_buffer->backup_capacity - ssd->dram->SSD3_buffer->backup_sector_count;
    ssd->dram->buffer_free_sectors[3].free_sector =
            ssd->dram->SSD4_buffer->backup_capacity - ssd->dram->SSD4_buffer->backup_sector_count;

    int max1 = -1; // Index of the largest value.
    int max2 = -1; // Index of the second-largest value.

    // Find the index with the most free sectors.
    for (int i = 0; i < size; i++) {
        if (i == excludeIndex) continue; // Skip the excluded index.
        if (max1 == -1 ||
            ssd->dram->buffer_free_sectors[i].free_sector >
            ssd->dram->buffer_free_sectors[max1].free_sector) {
            max1 = i;
        }
    }

    // Find the runner-up among the remaining entries.
    for (int i = 0; i < size; i++) {
        if (i == excludeIndex || i == max1) continue; // Skip both the excluded index and the first selection.
        if (max2 == -1 ||
            ssd->dram->buffer_free_sectors[i].free_sector >
            ssd->dram->buffer_free_sectors[max2].free_sector) {
            max2 = i;
        }
    }

    // Store the selected indices in the result.
    if (max1 == -1 || max2 == -1) {
        result.first = -1;
        result.second = -1;
    } else {
        result.first = max1;
        result.second = max2;
        // Order the result by decreasing free-sector count.
        if (ssd->dram->buffer_free_sectors[max1].free_sector <
            ssd->dram->buffer_free_sectors[max2].free_sector) {
            result.first = max2;
            result.second = max1;
        }
    }

    return result;
}


// Find the index with the largest host_queue_pos.
int findMaxHostQueuePosIndex(struct sub_request* arr[], int size) {
    if (size <= 0) {
        return -1; // An empty or invalid array has no maximum.
    }

    int maxIndex = 0;           // Index of the current maximum.
    int maxValue = arr[0]->host_queue_pos;  // Use the first entry as the initial maximum.
    int hasDuplicate = 0;       // Track whether the maximum occurs more than once.

    // Scan for a larger or equal queue position.
    for (int i = 1; i < size; i++) {
        if (arr[i]->host_queue_pos > maxValue) {
            maxValue = arr[i]->host_queue_pos;  // Update the maximum value.
            maxIndex = i;                      // Remember the index of the new maximum.
            hasDuplicate = 0;                  // A new maximum clears the earlier tie.
        } else if (arr[i]->host_queue_pos == maxValue) {
            hasDuplicate = 1;                  // Another entry has the same maximum.
        }
    }

    // Return -1 for a tie, otherwise return the unique maximum's index.
    return hasDuplicate ? -1 : maxIndex;
}

static void record_stripe_change(struct ssd_info *ssd, unsigned int lpn, unsigned int state)
{
    struct RaidInfo *stripe = &ssd->trip2Page[ssd->page2Trip[lpn]];
    stripe->allChange++;
    if (stripe->allChange == 1)
        stripe->changeState = state;
    else
        stripe->changeState |= state;
}

static void promote_member_entry(tHash *buffer, buf_node *entry)
{
    if (entry == buffer->buffer_head)
        return;

    if (entry == buffer->buffer_tail) {
        buffer->buffer_tail = entry->LRU_link_pre;
        buffer->buffer_tail->LRU_link_next = NULL;
    } else {
        entry->LRU_link_pre->LRU_link_next = entry->LRU_link_next;
        entry->LRU_link_next->LRU_link_pre = entry->LRU_link_pre;
    }

    entry->LRU_link_pre = NULL;
    entry->LRU_link_next = buffer->buffer_head;
    buffer->buffer_head->LRU_link_pre = entry;
    buffer->buffer_head = entry;
}

static void discard_member_tail(struct ssd_info *ssd, tHash *buffer,
                                unsigned int stored, int raid_id)
{
    buffer->buffer_sector_count -= size(stored);
    buf_node *entry = buffer->buffer_tail;
    hash_del(ssd, buffer, (HASH_NODE *)entry, raid_id);
    if (buffer->buffer_head->LRU_link_next == NULL) {
        buffer->buffer_head = NULL;
        buffer->buffer_tail = NULL;
    } else {
        buffer->buffer_tail = entry->LRU_link_pre;
        buffer->buffer_tail->LRU_link_next = NULL;
    }
    entry->LRU_link_next = NULL;
    entry->LRU_link_pre = NULL;
    hash_node_free(buffer, (HASH_NODE *)entry);
}

static void insert_new_member_page(struct ssd_info *ssd, tHash *buffer, unsigned int lpn,
                                   unsigned int state, unsigned int sectors, struct request *req,
                                   struct sub_request *incoming, int first_write)
{
    unsigned int free_sectors = buffer->max_buffer_sector - buffer->buffer_sector_count;
    int patch = incoming->patch;
    if (incoming->lpn != ssd->stripe.checkLpn) {
        buffer->write_miss_hit++;
        buffer->window_write_miss++;
    }
    if (free_sectors >= sectors) {
        buffer->write_free++;
    } else {
        int remaining = sectors - free_sectors;
        while (remaining > 0) {
            buf_node *victim = buffer->buffer_tail;
            struct sub_request *write = victim->sub;
            unsigned int stored = victim->stored;
            /* size() also emits the baseline's DEBUG trace at victim selection. */
            (void)size(stored);
            incoming->pop_sub = write;
            write->pop_sub_id = incoming->sub_id;
            write->pop_patch = patch;
            write->begin_time = incoming->begin_time;
            if (!victim->first_write)
                record_stripe_change(ssd, victim->group, stored);
            add_sub2channel(ssd, write, req);
            discard_member_tail(ssd, buffer, stored, write->raidNUM);
            remaining -= size(stored);
        }
    }

    buf_node *entry = malloc(sizeof(*entry));
    alloc_assert(entry, "buffer_group_node");
    memset(entry, 0, sizeof(*entry));
    entry->first_write = first_write;
    entry->sub = incoming;
    entry->group = lpn;
    entry->stored = state;
    entry->dirty_clean = state;
    entry->LRU_link_pre = NULL;
    entry->LRU_link_next = buffer->buffer_head;
    if (buffer->buffer_head != NULL)
        buffer->buffer_head->LRU_link_pre = entry;
    else
        buffer->buffer_tail = entry;
    buffer->buffer_head = entry;
    hash_add(buffer, (HASH_NODE *)entry);
    buffer->buffer_sector_count += sectors;
}

/* Make room for a missing sector of a page that is already in the buffer. */
static void evict_for_member_update(struct ssd_info *ssd, tHash *buffer,
                                    buf_node *resident, struct request *req)
{
    if (resident == buffer->buffer_tail) {
        /* Keep the resident page and evict its predecessor instead. */
        buf_node *victim = resident->LRU_link_pre;
        resident->LRU_link_pre = victim->LRU_link_pre;
        resident->LRU_link_pre->LRU_link_next = resident;
        resident->LRU_link_next = victim;
        victim->LRU_link_next = NULL;
        victim->LRU_link_pre = resident;
        buffer->buffer_tail = victim;
    }

    buf_node *victim = buffer->buffer_tail;
    struct sub_request *owner = victim->sub;
    struct sub_request *write = NULL;
    unsigned int stored = victim->stored;
    unsigned int sectors = size(stored);
    unsigned int lpn = victim->group;
    if (ssd->dram->map->map_entry[lpn].state == 0 &&
        ssd->parameter->allocation_scheme == 0 && ssd->parameter->dynamic_allocation == 2) {
        creat_sub_write_request_for_raid(ssd, lpn, stored, req,
                                         ~(0xffffffff << ssd->parameter->subpage_page));
    } else {
        record_stripe_change(ssd, lpn, stored);
        write = creat_sub_request(ssd, lpn, sectors, stored, req, WRITE, 0, ssd->page2Trip[lpn]);
    }
    if (req == NULL) {
        write->next_subs = owner->next_subs;
        owner->next_subs = write;
    }
    discard_member_tail(ssd, buffer, stored, owner->raidNUM);
    ssd->dram->buffer->write_miss_hit++;
}

static struct ssd_info *insert_member_write(struct ssd_info *ssd, int member,
                                            unsigned int lpn, int state, struct request *req,
                                            struct sub_request *incoming, int first_write)
{
#ifdef DEBUG
    printf("enter insert2buffer,  current time:%lld, lpn:%d, state:%d,\n",ssd->current_time,lpn,state);
#endif
    tHash *buffer = member_buffer(ssd->dram, member);
    state = ~(0xffffffff << ssd->parameter->subpage_page);
    unsigned int sectors = size(state);
    buf_node key;
    key.group = lpn;
    long position = -1;
    buf_node *entry = (buf_node *)hash_find(ssd, buffer, (HASH_NODE *)&key,
                                            incoming->raidNUM, &position);
    if (position >= 0 && incoming->lpn != ssd->stripe.checkLpn) {
        for (long range = position / 128; range < 16; ++range)
            buffer->range_write_hit[range]++;
    }
    if (entry == NULL) {
        insert_new_member_page(ssd, buffer, lpn, state, sectors, req, incoming, first_write);
        return ssd;
    }

    if (incoming->lpn != ssd->stripe.checkLpn)
        buffer->write_hit++;
    entry->read_count = 0;
    for (unsigned int i = 0; i < ssd->parameter->subpage_page; ++i) {
        if ((state >> i) % 2 == 0)
            continue;
        unsigned int lsn = lpn * ssd->parameter->subpage_page + i;
        if (entry->stored & (0x00000001 << i)) {
            if (req != NULL && lpn != ssd->stripe.checkLpn) {
                promote_member_entry(buffer, entry);
                req->complete_lsn_count++;
            }
            continue;
        }

        if (buffer->buffer_sector_count >= buffer->max_buffer_sector)
            evict_for_member_update(ssd, buffer, entry, req);

        unsigned int bit = 0x00000001 << (lsn % ssd->parameter->subpage_page);
        promote_member_entry(buffer, entry);
        entry->stored |= bit;
        entry->dirty_clean |= bit;
        /* Only SSD3 and SSD4 charge a newly added sector on a partial hit. */
        if (member >= 2)
            buffer->buffer_sector_count++;
    }
    return ssd;
}

struct ssd_info *insert_2_SSD1_buffer(struct ssd_info *ssd, unsigned int lpn, int state,
                                      struct sub_request *sub, struct request *req,
                                      struct sub_request *buffer_sub, int first_write, int last_sub_pop)
{
    return insert_member_write(ssd, 0, lpn, state, req, buffer_sub, first_write);
}

struct ssd_info *insert_2_SSD2_buffer(struct ssd_info *ssd, unsigned int lpn, int state,
                                      struct sub_request *sub, struct request *req,
                                      struct sub_request *buffer_sub, int first_write, int last_sub_pop)
{
    return insert_member_write(ssd, 1, lpn, state, req, buffer_sub, first_write);
}

struct ssd_info *insert_2_SSD3_buffer(struct ssd_info *ssd, unsigned int lpn, int state,
                                      struct sub_request *sub, struct request *req,
                                      struct sub_request *buffer_sub, int first_write, int last_sub_pop)
{
    return insert_member_write(ssd, 2, lpn, state, req, buffer_sub, first_write);
}

struct ssd_info *insert_2_SSD4_buffer(struct ssd_info *ssd, unsigned int lpn, int state,
                                      struct sub_request *sub, struct request *req,
                                      struct sub_request *buffer_sub, int first_write, int last_sub_pop)
{
    return insert_member_write(ssd, 3, lpn, state, req, buffer_sub, first_write);
}

void add_sub_to_host_queue(struct ssd_info *ssd,struct sub_request * sub){
    int queue_num = sub->location->channel;
    if(queue_num < 0 || queue_num >3){
        printf("queue_num Error!\n");
        abort();
    }
    if(ssd->host_queue[queue_num].host_queue_head == NULL){
        ssd->host_queue[queue_num].host_queue_head = sub;
        ssd->host_queue[queue_num].host_queue_tail = sub;
    }else{
        ssd->host_queue[queue_num].host_queue_tail->host_queue_next = sub;
        ssd->host_queue[queue_num].host_queue_tail = sub;
    }
    ssd->host_queue[queue_num].queue_length++;
    sub->host_queue_pos = ssd->host_queue[queue_num].queue_length;
    if(ssd->host_queue[queue_num].queue_length >= 2000){
        ssd->crowded_flag = 1;
    }
    switch (sub->location->channel) {
        case 0:
            if(ssd->host_queue[0].queue_length > ssd->ssd1_count){
                ssd->ssd1_count = ssd->host_queue[0].queue_length;
            }
            break;
        case 1:
            if(ssd->host_queue[1].queue_length > ssd->ssd2_count){
                ssd->ssd2_count = ssd->host_queue[1].queue_length;
            }
            break;
        case 2:
            if(ssd->host_queue[2].queue_length > ssd->ssd3_count){
                ssd->ssd3_count = ssd->host_queue[2].queue_length;
            }
            break;
        case 3:
            if(ssd->host_queue[3].queue_length > ssd->ssd4_count){
                ssd->ssd4_count = ssd->host_queue[3].queue_length;
            }
            break;
    }
}

void update_sub_complete_info(struct ssd_info* ssd,int patch_id,int sub_id){
    int pos = -1;
//    int patch_id = sub->patch;
    for(int i = 0;i < STRIPENUM;i++){
        if(ssd->stripe_patchs[patch_id].completed_sub_flag[i] == sub_id){
            pos = i;
            ssd->stripe_patchs[patch_id].completed_sub_flag[i] = -1;
            break;
        }
        struct sub_request * sub = ssd->stripe_patchs[patch_id].change_sub[i];
    }
    if(pos == -1){
        abort();
    }

}

int countMinIndex(struct ssd_info *ssd,int arr[], int size) {
    if (size <= 0) return -1; // Return -1 for an empty array.

    int minIndex = 0;
    int minValue = arr[0];

    for (int i = 0; i < size; i++) {
        if (arr[i] < minValue) {
            minValue = arr[i];
            minIndex = i;
        }
    }
    switch (minIndex) {
        case 0:
            ssd->ssd1_patch_count++;
            break;
        case 1:
            ssd->ssd2_patch_count++;
            break;
        case 2:
            ssd->ssd3_patch_count++;
            break;
        case 3:
            ssd->ssd4_patch_count++;
            break;
        default:
            abort();
    }
    return minIndex;
}

int findMaxIndex(int arr[], int size) {
    if (size <= 0) return -1; // Return -1 for an empty array.

    int maxIndex = 0;
    int maxValue = arr[0];

    for (int i = 0; i < size; i++) {
        if (arr[i] > maxValue) {
            maxValue = arr[i];
            maxIndex = i;
        }
    }
    return maxIndex;
}

void add_crowded_last_sub(struct ssd_info *ssd,struct sub_request *sub){
    if(ssd->waiting_sub_head == NULL){
        ssd->waiting_sub_head = sub;
        ssd->waiting_sub_tail = sub;
    }else{
        ssd->waiting_sub_tail->crowded_next = sub;
        ssd->waiting_sub_tail = sub;
    }
}

void allocate_space(struct ssd_info *ssd,int min_ssd){
    int trigger_flag = 0;
    switch (min_ssd) {
        double free_capacity;
        case 0:
            free_capacity = (double)ssd->dram->SSD1_buffer->backup_sector_count / ssd->dram->SSD1_buffer->backup_capacity;
            if(free_capacity <=0.5){
                unsigned int extra_capacity = (ssd->dram->SSD1_buffer->backup_capacity - ssd->dram->SSD1_buffer->backup_sector_count)/2;
                ssd->dram->SSD1_buffer->buffer_sector_count -= extra_capacity;
                ssd->dram->SSD1_buffer->extra_buffer += extra_capacity;
                ssd->dram->SSD1_buffer->backup_sector_count += extra_capacity;
                ssd->ssd_num = 0;
                trigger_flag = 1;
                if(ssd->dram->SSD1_buffer->backup_sector_count > ssd->max_ssd1){
                    ssd->max_ssd1 = ssd->dram->SSD1_buffer->backup_sector_count;
                }
            }
            break;
        case 1:
            free_capacity = (double)ssd->dram->SSD2_buffer->backup_sector_count / ssd->dram->SSD2_buffer->backup_capacity;
            if(free_capacity <=0.5){
                unsigned int extra_capacity = (ssd->dram->SSD2_buffer->backup_capacity - ssd->dram->SSD2_buffer->backup_sector_count)/2;
                ssd->dram->SSD2_buffer->buffer_sector_count -= extra_capacity;
                ssd->dram->SSD2_buffer->extra_buffer += extra_capacity;
                ssd->dram->SSD2_buffer->backup_sector_count += extra_capacity;
                ssd->ssd_num = 1;
                trigger_flag = 1;
                if(ssd->dram->SSD2_buffer->backup_sector_count > ssd->max_ssd2){
                    ssd->max_ssd2 = ssd->dram->SSD2_buffer->backup_sector_count;
                }
            }
            break;
        case 2:
            free_capacity = (double)ssd->dram->SSD3_buffer->backup_sector_count / ssd->dram->SSD3_buffer->backup_capacity;
            if(free_capacity <=0.5){
                unsigned int extra_capacity = (ssd->dram->SSD3_buffer->backup_capacity - ssd->dram->SSD3_buffer->backup_sector_count)/2;
                ssd->dram->SSD3_buffer->buffer_sector_count -= extra_capacity;
                ssd->dram->SSD3_buffer->extra_buffer += extra_capacity;
                ssd->dram->SSD3_buffer->backup_sector_count += extra_capacity;
                ssd->ssd_num = 2;
                trigger_flag = 1;
                if(ssd->dram->SSD3_buffer->backup_sector_count > ssd->max_ssd3){
                    ssd->max_ssd3 = ssd->dram->SSD3_buffer->backup_sector_count;
                }
            }
            break;
        case 3:
            free_capacity = (double)ssd->dram->SSD4_buffer->backup_sector_count / ssd->dram->SSD4_buffer->backup_capacity;
            if(free_capacity <=0.5){
                unsigned int extra_capacity = (ssd->dram->SSD4_buffer->backup_capacity - ssd->dram->SSD4_buffer->backup_sector_count)/2;
                ssd->dram->SSD4_buffer->buffer_sector_count -= extra_capacity;
                ssd->dram->SSD4_buffer->extra_buffer += extra_capacity;
                ssd->dram->SSD4_buffer->backup_sector_count += extra_capacity;
                ssd->ssd_num = 3;
                trigger_flag = 1;
                if(ssd->dram->SSD4_buffer->backup_sector_count > ssd->max_ssd4){
                    ssd->max_ssd4 = ssd->dram->SSD4_buffer->backup_sector_count;
                }
            }
            break;
        default:
            break;
    }
    ssd->ssd1_count = 0;
    ssd->ssd1_patch_count = 0;
    ssd->ssd2_patch_count = 0;
    ssd->ssd3_patch_count = 0;
    ssd->ssd4_patch_count = 0;
    if(trigger_flag == 1){
        ssd->trigger_count++;
    }
}

void start_backup(struct ssd_info *ssd,int first_ssd,int second_ssd,struct sub_request *sub){
    int buffer_free_capacity[4];
    struct sub_request *backup_sub1, *backup_sub2;
    // ssd->ssd1_count++;
    backup_sub1 = copy_sub_request(sub);
    backup_sub2  = copy_sub_request(sub);
    sub->backup_sub = backup_sub1;
    backup_sub1->first = first_ssd;
    backup_sub1->second = second_ssd;
    if(sub->new_write == 1){
        sub->first = first_ssd;
        sub->second = second_ssd;
        add_last_sub_to_buffer(ssd,first_ssd,backup_sub1,0);
        add_last_sub_to_buffer(ssd,second_ssd,backup_sub2,0);
    }else{
        ssd->stripe_patchs[sub->patch].temp_store_ssd1 = first_ssd;
        ssd->stripe_patchs[sub->patch].temp_store_ssd2 = second_ssd;
        add_last_sub_to_buffer(ssd,first_ssd,backup_sub1,0);
        add_last_sub_to_buffer(ssd,second_ssd,backup_sub2,0);
        ssd->stripe_patchs[sub->patch].last_sub_id = sub->sub_id;
        sub->update_flag = 1;
        ssd->stripe_patchs[sub->patch].last_sub = sub;
        ssd->update_sector += size(sub->state);
    }

}

int64_t predict_complete_time(struct ssd_info *ssd,struct sub_request *sub){
    int sub_channel = sub->location->channel;
    int chip_sub_count[4] = {0};
    int total_count = 0;
    int64_t predict_time = 0;
    struct sub_request *pre = ssd->channel_head[sub_channel].subs_w_head;
    while(pre != sub){
        total_count++;
        switch (pre->location->chip) {
            case 0:
                chip_sub_count[0]++;
                break;
            case 1:
                chip_sub_count[1]++;
                break;
            case 2:
                chip_sub_count[2]++;
                break;
            case 3:
                chip_sub_count[3]++;
                break;
            default:
                abort();
        }
        pre = pre->next_node;
    }
    if(pre == NULL){
        abort();
    }
    for(int i = 0; i <= sub->location->chip;i++){
        total_count += chip_sub_count[i];
    }
    sub->channel_queue_pos = total_count;

    switch (sub_channel) {
        case 0:
            predict_time = ssd->ssd1_process_speed * total_count;
            return predict_time;
        case 1:
            predict_time = ssd->ssd2_process_speed * total_count;
            return predict_time;
        case 2:
            predict_time = ssd->ssd3_process_speed * total_count;
            return predict_time;
        case 3:
            predict_time = ssd->ssd4_process_speed * total_count;
            return predict_time;
        default:
            abort();
    }
}

bool start_patch_copy(struct ssd_info *ssd,struct sub_request *sub,int current_channel){
    struct sub_request *backup_sub1, *backup_sub2;
    bool enough1 = false;
    bool enough2 = false;
    int flag = 0;
    int first_use_flag = 0;
    int second_use_flag = 0;
    int first_ssd = -1,second_ssd = -1;
    struct MinTwoIndices free_buffer = find_Two_Free_Buffer(ssd,STRIPENUM,-1);
    enough1 = is_enough_for_last_sub_to_buffer(ssd,free_buffer.first,sub);
    if(enough1){
        first_ssd = free_buffer.first;
        first_use_flag = 1;
    }

    enough2 = is_enough_for_last_sub_to_buffer(ssd,free_buffer.second,sub);
    if(enough2){
        second_ssd = free_buffer.second;
    }
    if(enough1 && enough2){
        start_backup(ssd,first_ssd,second_ssd,sub);
        return true;
    }
    return false;
}


void add_processing_backup_sub(struct ssd_info *ssd,struct sub_request *sub){
    if(ssd->backup_sub_head == NULL){
        ssd->backup_sub_head = sub;
        ssd->backup_sub_tail = sub;
    }else{
        ssd->backup_sub_tail->next_processing_back_sub = sub;
        ssd->backup_sub_tail = sub;
    }
    ssd->backup_sub_length++;
}

void del_processing_backup_sub(struct ssd_info *ssd,struct sub_request *sub){
    struct sub_request *pre,*current;
    int flag = 0;
    if(sub == ssd->backup_sub_head){
        ssd->backup_sub_head = ssd->backup_sub_head->next_processing_back_sub;
        if(ssd->backup_sub_head == NULL){
            ssd->backup_sub_tail = NULL;
        }
    }else{
        pre = ssd->backup_sub_head;
        current = ssd->backup_sub_head->next_processing_back_sub;
        while(current != NULL){
            if(current == sub){
                pre->next_processing_back_sub = current->next_processing_back_sub;
                current->next_processing_back_sub = NULL;
                if(pre->next_processing_back_sub == NULL){
                    ssd->backup_sub_tail = pre;
                }
                flag = 1;
                break;
            }
            pre = current;
            current = current->next_processing_back_sub;
        }
        if(flag == 0){
            abort();
        }
    }
    ssd->backup_sub_length--;
}

void add_backup_sub_to_pop_sub(struct sub_request *pop_sub,struct sub_request *backup_sub){
    struct sub_request *pre = pop_sub;
    while(pre->next_backup_sub != NULL){
        pre = pre->next_backup_sub;
    }
    if(pre->next_backup_sub == NULL){
        pre->next_backup_sub = backup_sub;
    }else{
        abort();
    }
}

void add_processing_sub(struct ssd_info *ssd,struct sub_request *sub){
    int flag = 0;
    for(int i = 0; i < STRIPENUM;i++){
        if(ssd->processing_sub[i] == NULL){
            ssd->processing_sub[i] = sub;
            sub->processing_flag = 1;
            flag = 1;
            break;
        }
    }
    if(flag == 0){
        abort();
    }
}

bool del_processing_sub(struct ssd_info *ssd,struct sub_request *sub){
    int flag = 0;
    int complete_flag = 0;
    for(int i = 0;i < STRIPENUM;i++){
        if(ssd->processing_sub[i] == sub){
            ssd->processing_sub[i] = NULL;
            flag = 1;
            break;
        }
    }
    if(flag == 0){
        abort();
    }
    for(int k = 0;k < STRIPENUM;k++){
        if(ssd->processing_sub[k] != NULL){
            complete_flag = 1;
            break;
        }
    }
    if(complete_flag == 0){
        return true;
    }else{
        return false;
    }
}

void count_sub_of_ssd(struct ssd_info *ssd){

    if(ssd->dram->SSD1_buffer->Blocked_Count > ssd->dram->SSD1_buffer->Max_Blocked_Count){
        ssd->dram->SSD1_buffer->Max_Blocked_Count = ssd->dram->SSD1_buffer->Blocked_Count;
    }
    if(ssd->dram->SSD2_buffer->Blocked_Count > ssd->dram->SSD2_buffer->Max_Blocked_Count){
        ssd->dram->SSD2_buffer->Max_Blocked_Count = ssd->dram->SSD2_buffer->Blocked_Count;
    }
    if(ssd->dram->SSD3_buffer->Blocked_Count > ssd->dram->SSD3_buffer->Max_Blocked_Count){
        ssd->dram->SSD3_buffer->Max_Blocked_Count = ssd->dram->SSD3_buffer->Blocked_Count;
    }
    if(ssd->dram->SSD4_buffer->Blocked_Count > ssd->dram->SSD4_buffer->Max_Blocked_Count){
        ssd->dram->SSD4_buffer->Max_Blocked_Count = ssd->dram->SSD4_buffer->Blocked_Count;
    }
    
    ssd->dram->SSD1_buffer->Blocked_Count = 0;
    ssd->dram->SSD2_buffer->Blocked_Count = 0;
    ssd->dram->SSD3_buffer->Blocked_Count = 0;
    ssd->dram->SSD4_buffer->Blocked_Count = 0;

}

void blocked_sub_of_ssd(struct ssd_info *ssd,int ssd_id){
    ssd_id = ssd_id % 4;
    switch (ssd_id) {
        case 0:
            ssd->dram->SSD1_buffer->blocked_trigger_count++;
            ssd->dram->SSD1_buffer->per_round_blocked_count++;
            break;
        case 1:
            ssd->dram->SSD2_buffer->blocked_trigger_count++;
            ssd->dram->SSD2_buffer->per_round_blocked_count++;
            break;
        case 2:
            ssd->dram->SSD3_buffer->blocked_trigger_count++;
            ssd->dram->SSD3_buffer->per_round_blocked_count++;
            break;
        case 3:
            ssd->dram->SSD4_buffer->blocked_trigger_count++;
            ssd->dram->SSD4_buffer->per_round_blocked_count++;
            break;
        default:
            printf("ssd_id ERROR!\n");
            break;
    }
}

void count_waiting_sub_in_ssd(struct ssd_info *ssd){
    struct sub_request * channel1_head = ssd->channel_head[0].subs_w_head;
    struct sub_request * channel2_head = ssd->channel_head[1].subs_w_head;
    struct sub_request * channel3_head = ssd->channel_head[2].subs_w_head;
    struct sub_request * channel4_head = ssd->channel_head[3].subs_w_head;
    int channel1_blocked_sub = 0;
    int channel2_blocked_sub = 0;
    int channel3_blocked_sub = 0;
    int channel4_blocked_sub = 0;

    while(channel1_head != NULL){
        channel1_head = channel1_head->next_node;
        channel1_blocked_sub++;
    }
    while(channel2_head != NULL){
        channel2_head = channel2_head->next_node;
        channel2_blocked_sub++;
    }
    while(channel3_head != NULL){
        channel3_head = channel3_head->next_node;
        channel3_blocked_sub++;
    }
    while(channel4_head != NULL){
        channel4_head = channel4_head->next_node;
        channel4_blocked_sub++;
    }

    channel1_blocked_sub++;
    channel2_blocked_sub++;
    channel3_blocked_sub++;
    channel4_blocked_sub++;
    ssd->dram->SSD1_buffer->Blocked_Count += channel1_blocked_sub;
    ssd->dram->SSD2_buffer->Blocked_Count += channel2_blocked_sub;
    ssd->dram->SSD3_buffer->Blocked_Count += channel3_blocked_sub;
    ssd->dram->SSD4_buffer->Blocked_Count += channel4_blocked_sub;
    ssd->dram->SSD1_buffer->total_blocked_count += ssd->dram->SSD1_buffer->Blocked_Count;
    ssd->dram->SSD2_buffer->total_blocked_count += ssd->dram->SSD2_buffer->Blocked_Count;
    ssd->dram->SSD3_buffer->total_blocked_count += ssd->dram->SSD3_buffer->Blocked_Count;
    ssd->dram->SSD4_buffer->total_blocked_count += ssd->dram->SSD4_buffer->Blocked_Count;
    
}

void trans_new_sub_to_buffer(struct ssd_info *ssd,int patchID) {;
    struct sub_request *sub;
    int flag = 0;

    for(int i = 0; i < STRIPENUM; i++) {
        if (ssd->stripe_patchs[patchID].change_sub[i] != NULL) {
            sub = ssd->stripe_patchs[patchID].change_sub[i];
            int ssd_id = sub->location->channel;
            insert_buffer(ssd, sub->location->channel, sub->lpn, sub->state, NULL, sub->req, sub, 1, 0);
            if (sub->pop_sub == NULL) {
                sub->new_write_last_sub = 0;
                update_patch_info(ssd, sub->patch);
                if(ssd_id == 0){
                    ssd->dram->SSD1_buffer->total_time_service_sub += 1000;
                    ssd->dram->SSD1_buffer->total_sub_count++;
                }else if(ssd_id == 1){
                    ssd->dram->SSD2_buffer->total_time_service_sub += 1000;
                    ssd->dram->SSD2_buffer->total_sub_count++;
                }else if(ssd_id == 2){
                    ssd->dram->SSD3_buffer->total_time_service_sub += 1000;
                    ssd->dram->SSD3_buffer->total_sub_count++;
                }else if(ssd_id == 3){
                    ssd->dram->SSD4_buffer->total_time_service_sub += 1000;
                    ssd->dram->SSD4_buffer->total_sub_count++;
                }
            }else{
                count_waiting_sub_in_ssd(ssd);
                count_sub_of_ssd(ssd);
                blocked_sub_of_ssd(ssd,ssd_id);
                sub->pop_sub->first_write = 1;
                if(sub->new_write_last_sub == 1){
                    sub->pop_sub->new_write_last_sub = 1;
                    sub->new_write_last_sub = 0;
                }
                add_processing_backup_sub(ssd,sub->pop_sub);
                flag = 1;
            }
        }
    }
}

void trans_sub_from_host_to_buffer(struct ssd_info *ssd,int patchID) {;
    struct sub_request *sub;
    int flag = 0;

    for(int i = 0; i < STRIPENUM; i++) {
        if (ssd->stripe_patchs[patchID].change_sub[i] != NULL) {
            sub = ssd->stripe_patchs[patchID].change_sub[i];
            int ssd_id = sub->location->channel;
            insert_buffer(ssd, sub->location->channel, sub->lpn, sub->state, NULL, sub->req, sub, 0, 0);
            sub->first_write = 0;
            if (sub->pop_sub == NULL) {
                int patch = sub->patch;
                update_patch_info(ssd, sub->patch);
                sub->req->new_write_flag = 0;
                sub->req->temp_time = ssd->current_time;
                if(sub->new_write_last_sub == 0){
                    del_sub_from_request(ssd, sub->req, sub);
                }
                if(sub->new_write_last_sub == 1){
                    sub->new_write_last_sub = 0;
                }
                if(ssd_id == 0){
                    ssd->dram->SSD1_buffer->total_time_service_sub += 1000;
                    ssd->dram->SSD1_buffer->total_sub_count++;
                }else if(ssd_id == 1){
                    ssd->dram->SSD2_buffer->total_time_service_sub += 1000;
                    ssd->dram->SSD2_buffer->total_sub_count++;
                }else if(ssd_id == 2){
                    ssd->dram->SSD3_buffer->total_time_service_sub += 1000;
                    ssd->dram->SSD3_buffer->total_sub_count++;
                }else if(ssd_id == 3){
                    ssd->dram->SSD4_buffer->total_time_service_sub += 1000;
                    ssd->dram->SSD4_buffer->total_sub_count++;
                }
            } else {
                blocked_sub_of_ssd(ssd,ssd_id);
                count_waiting_sub_in_ssd(ssd);
                count_sub_of_ssd(ssd);
                struct request *request;
                request = sub->req;
                int patchID = sub->patch;
                sub->pop_sub->next_subs = request->subs;
                request->subs = sub->pop_sub;
                sub->pop_sub->req = sub->req;
                sub->pop_sub->first_write = 0;
                sub->pop_sub->new_write = 0;
                del_sub_from_request(ssd, sub->req, sub);
                request->all++;
                request->now++;
                request->lastest_process_sub = sub;
                sub->new_write_last_sub = 0;


            }
        }
    }
}

static void record_cr(struct ssd_info *ssd, int record_size)
{
    int sum = ssd->dram->SSD1_buffer->buffer_sector_count + ssd->dram->SSD1_buffer->buffer_sector_count +
              ssd->dram->SSD1_buffer->buffer_sector_count + ssd->dram->SSD1_buffer->buffer_sector_count -
              4 * ssd->dram->SSD1_buffer->max_buffer_sector;
    if(ssd->circle_times >= 0){
        if(ssd->dram_file == NULL)
            return;
        if(ssd->window_record <= record_size * 1024 || sum != 0){
            if(ssd->window_record == 0 && ssd->circle_times == 0){
                for(int iter = 0; iter < 16; iter++){
                    ssd->dram->SSD1_buffer->dram_hit[iter] = 0;
                    ssd->dram->SSD1_buffer->window_write_miss = 0;
                    ssd->dram->SSD2_buffer->dram_hit[iter] = 0;
                    ssd->dram->SSD2_buffer->window_write_miss = 0;
                    ssd->dram->SSD3_buffer->dram_hit[iter] = 0;
                    ssd->dram->SSD3_buffer->window_write_miss = 0;
                    ssd->dram->SSD4_buffer->dram_hit[iter] = 0;
                    ssd->dram->SSD4_buffer->window_write_miss = 0;
                }
            }
            ssd->window_record++;
        }else{
            for(int iter = 0; iter < 16; iter++){
                ssd->dram->SSD1_buffer->dram_hit[iter] = (double)ssd->dram->SSD1_buffer->range_write_hit[iter] /
                        (ssd->dram->SSD1_buffer->range_write_hit[15] + ssd->dram->SSD1_buffer->window_write_miss);
                fprintf(ssd->dram_file, "%d, %lf, %lf\n", 1, ((iter + 1) * 2/32.0), ssd->dram->SSD1_buffer->dram_hit[iter]);
                ssd->dram->SSD2_buffer->dram_hit[iter] = (double)ssd->dram->SSD2_buffer->range_write_hit[iter] /
                        (ssd->dram->SSD2_buffer->range_write_hit[15] + ssd->dram->SSD2_buffer->window_write_miss);
                fprintf(ssd->dram_file, "%d, %lf, %lf\n", 2, ((iter + 1) * 2/32.0), ssd->dram->SSD2_buffer->dram_hit[iter]);
                ssd->dram->SSD3_buffer->dram_hit[iter] = (double)ssd->dram->SSD3_buffer->range_write_hit[iter] /
                        (ssd->dram->SSD3_buffer->range_write_hit[15] + ssd->dram->SSD3_buffer->window_write_miss);
                fprintf(ssd->dram_file, "%d, %lf, %lf\n", 3, ((iter + 1) * 2/32.0), ssd->dram->SSD3_buffer->dram_hit[iter]);
                ssd->dram->SSD4_buffer->dram_hit[iter] = (double)ssd->dram->SSD4_buffer->range_write_hit[iter] /
                        (ssd->dram->SSD4_buffer->range_write_hit[15] + ssd->dram->SSD4_buffer->window_write_miss);
                fprintf(ssd->dram_file, "%d, %lf, %lf\n", 4, ((iter + 1) * 2/32.0), ssd->dram->SSD4_buffer->dram_hit[iter]);
            }
            ssd->circle_times++;
            ssd->window_record = 0;
        }
        if(ssd->circle_times == 4){
            fclose(ssd->dram_file);
            ssd->dram_file = NULL;
            ssd->circle_times = -1;
        }
    }else{
        printf("not until to calulate");
    }
}

void insert_buffer(struct ssd_info *ssd,int sub_ssd,unsigned int lpn,int state,struct sub_request *sub,struct request *req,struct sub_request * buffer_sub,int first_write,int last_sub_pop)
{
    if (sub_ssd < 0 || sub_ssd > 7) {
        printf("Error sub_ssd!");
        abort();
    }
    record_cr(ssd, 32);
    insert_member_write(ssd, sub_ssd % 4, lpn, state, req, buffer_sub, first_write);
}


/* Find an active block with space for the next write in this plane. */
Status  find_active_block(struct ssd_info *ssd,unsigned int channel,unsigned int chip,unsigned int die,unsigned int plane)
{
	unsigned int active_block;
	unsigned int free_page_num=0;
	unsigned int count=0;
	unsigned int gc_processing=FALSE;


	active_block=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].active_block;
	free_page_num=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].free_page_num;
	gc_processing=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].fast_erase;
	if(ssd->same_block_flag == 1){
		active_block=(active_block+1)%ssd->parameter->block_plane;	
		free_page_num=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].free_page_num;
		gc_processing=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].fast_erase;
	}
	while((free_page_num==0)&&(count<ssd->parameter->block_plane))
	{
		active_block=(active_block+1)%ssd->parameter->block_plane;	
		free_page_num=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].free_page_num;
		gc_processing=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].fast_erase;
		count++;
	}
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].active_block=active_block;
	if(count<ssd->parameter->block_plane)
	{
		return SUCCESS;
	}
	else
	{
		return FAILURE;
	}
}




/* Advance the block's write position, update free-page counters and return the
 * allocated PPN. */
Status write_page(struct ssd_info *ssd,unsigned int channel,unsigned int chip,unsigned int die,unsigned int plane,unsigned int active_block,unsigned int *ppn)
{
	int last_write_page=0;
	last_write_page=++(ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].last_write_page);	
	if(last_write_page>=(int)(ssd->parameter->page_block))
	{
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].last_write_page=0;
		printf("AAA error! the last write page larger than 64!!\n");
		return ERROR;
	}
		
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].free_page_num--; 
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].free_page--;
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].page_head[last_write_page].written_count++;
	ssd->write_flash_count++;
	//====================================================================================
	if(last_write_page%3 == 0){
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].free_lsb_num--;
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].free_lsb_num--;
		ssd->free_lsb_count--;
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].last_write_lsb = last_write_page;
		ssd->write_lsb_count++;
		ssd->newest_write_lsb_count++;
		}
	else if(last_write_page%3==2){
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].free_msb_num--;
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].last_write_msb = last_write_page;
		ssd->write_msb_count++;
		ssd->free_msb_count--;
		ssd->newest_write_msb_count++;
		}
	else{
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].free_csb_num--;
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[active_block].last_write_csb = last_write_page;
		ssd->write_csb_count++;
		ssd->free_csb_count--;
		ssd->newest_write_csb_count++;
		}
	//====================================================================================
	*ppn=find_ppn(ssd,channel,chip,die,plane,active_block,last_write_page);

	return SUCCESS;
}

/* Find a waiting write for the same logical page, matching the stripe for parity
 * writes. */

struct sub_request *find_same_sub_write(struct ssd_info * ssd, int lpn, int raidID){
	struct request *nowreq = ssd->request_queue;
	struct sub_request *sub;
	while(nowreq){
		if(nowreq->operation == WRITE){
			sub	= nowreq->subs;
			while(sub){
				if(sub->lpn == lpn && sub->raidNUM == raidID){
					return sub;
				}
				sub = sub->next_subs;
			}
		}
		nowreq = nowreq->next_node;
	}
	sub	= ssd->raidReq->subs;
	while(sub){
		if(sub->lpn == lpn && sub->raidNUM == raidID){
			return sub;
		}
		sub = sub->next_subs;
	}
	return NULL;
}

struct sub_request * creat_sub_request(struct ssd_info * ssd,unsigned int lpn,int size,unsigned int state,struct request * req,unsigned int operation, unsigned int target_page_type, unsigned int raidID)
{
    struct sub_request* sub=NULL,* sub_r=NULL;
    struct channel_info * p_ch=NULL;
    struct local * loc=NULL;
    unsigned int flag=0;

    sub = (struct sub_request*)malloc(sizeof(struct sub_request));                        /* Allocate the subrequest. */
    alloc_assert(sub,"sub_request");
    memset(sub,0, sizeof(struct sub_request));

    if(sub==NULL)
    {
        return NULL;
    }
    sub->location=NULL;
    sub->next_node=NULL;
    sub->next_subs=NULL;
    sub->update=NULL;
    sub->readXorFlag = 0;
    sub->target_page_type = target_page_type;
    sub->readRaidLpn = 0;
    sub->req = req;
    sub->raidNUM = raidID;
    // Attach the read subrequest to its parent request.
    if(req!=NULL && req->operation == READ)
    {
        sub->next_subs = req->subs;
        req->subs = sub;
    }
    /* Parity reads use the stripe location, while data reads use the LPN mapping. */
    if(operation == READ && lpn == ssd->stripe.checkLpn){
        // Initialize the parity read.
        // Look up parity through the stripe because all stripes share the parity LPN.
        loc=(struct local *)malloc(sizeof(struct local));
        alloc_assert(loc,"location");
        memset(loc,0, sizeof(struct local));

        loc->channel = ssd->trip2Page[raidID].location->channel;
        loc->chip = ssd->trip2Page[raidID].location->chip;
        loc->plane = ssd->trip2Page[raidID].location->plane;
        loc->die = ssd->trip2Page[raidID].location->die;
        loc->block = ssd->trip2Page[raidID].location->block;
        loc->page = ssd->trip2Page[raidID].location->page;

        sub->location=loc;
        sub->begin_time = ssd->current_time;
        sub->current_state = SR_WAIT;
        sub->current_time=MAX_INT64;
        sub->next_state = SR_R_C_A_TRANSFER;

        sub->lpn = lpn;
        sub->size= size;
        sub->current_time=ssd->current_time;
        sub->begin_time = ssd->current_time;

        p_ch = &ssd->channel_head[loc->channel];
        sub->ppn = find_ppn(ssd, loc->channel, loc->chip, loc->die, loc->plane, loc->block, loc->page);
        sub->operation = READ;
        sub->state=(ssd->dram->map->map_entry[lpn].state&0x7fffffff);
        // Append the read to the channel's read queue.
        if(p_ch->subs_r_tail!=NULL){
            p_ch->subs_r_tail->next_node=sub;
            p_ch->subs_r_tail=sub;
        }else{
            p_ch->subs_r_head=sub;
            p_ch->subs_r_tail=sub;
        }
        p_ch->read_queue_length++;

    }
    else if (operation == READ){
        // Use the data page's LPN-to-PPN mapping to find its location.
        loc = find_location(ssd,ssd->dram->map->map_entry[lpn].pn);
        ssd->read2++;
        sub->location=loc;
        sub->begin_time = ssd->current_time;
        sub->current_state = SR_WAIT;
        sub->current_time=MAX_INT64;
        sub->next_state = SR_R_C_A_TRANSFER;
        sub->next_state_predict_time=MAX_INT64;
        sub->lpn = lpn;
        sub->size=size;

        p_ch = &ssd->channel_head[loc->channel];
        sub->ppn = ssd->dram->map->map_entry[lpn].pn;
        sub->operation = READ;
        sub->state=(ssd->dram->map->map_entry[lpn].state&0x7fffffff);
        sub_r=p_ch->subs_r_head;
        flag=0;// Duplicate-read detection is disabled here.

        if (flag==0){	// Queue the read when it has no coalesced request.
            int i = 0;
            if(ssd->dram->map->map_entry[lpn].state == 0){// Handle a read with no mapped sectors.
                for(i = 0; i < ssd->stripe.all; ++i){
                    if(ssd->stripe.req[i].lpn == lpn && ssd->stripe.req[i].state != 0){
                        sub->current_state = SR_R_DATA_TRANSFER;
                        sub->current_time=ssd->current_time;
                        sub->next_state = SR_COMPLETE;
                        sub->next_state_predict_time=ssd->current_time+1000;
                        sub->complete_time=ssd->current_time+1000;
                        break;
                    }
                }
            }
            // Append reads that still need flash service.
            if(sub->current_state != SR_R_DATA_TRANSFER){
                if(p_ch->subs_r_tail!=NULL)
                {
                    p_ch->subs_r_tail->next_node=sub;
                    p_ch->subs_r_tail=sub;
                }
                else
                {
                    p_ch->subs_r_head=sub;
                    p_ch->subs_r_tail=sub;
                }
                p_ch->read_queue_length++;
            }
        }
        else
        {
            sub->current_state = SR_R_DATA_TRANSFER;
            sub->current_time=ssd->current_time;
            sub->next_state = SR_COMPLETE;
            sub->next_state_predict_time=ssd->current_time+1000;
            sub->complete_time=ssd->current_time+1000;
        }
    }
        /* Create a write subrequest. */
    else if(operation == WRITE)
    {
        /*add by winks*/
        unsigned long offset_map_write_block;
        unsigned int pos_map_write_block;
        static unsigned int write_request_count = 0;
        /*end add by winks*/
        if(sub->raidNUM == 0)
            abort();
        // Link the subrequest at the head of its parent request's list.
        sub->next_subs = req->subs;
        req->subs = sub;
        req->now++;
        req->all++;
        sub->ppn=0;
        sub->operation = WRITE;
        sub->location=(struct local *)malloc(sizeof(struct local));
        alloc_assert(sub->location,"sub->location");
        memset(sub->location,0, sizeof(struct local));
        ssd->page2Trip[lpn] = sub->raidNUM;
        sub->current_state=SR_WAIT;
        sub->current_time=ssd->current_time;
        sub->lpn=lpn;
        sub->size=size;
        sub->state=state;
        sub->begin_time=ssd->current_time;
        /*add by winks*/

        sub->write_freqently = 0;
        sub->ppn = 0;

        /*end add by winks*/
        if (allocate_location(ssd ,sub)==ERROR)
        {
            free(sub->location);
            sub->location=NULL;
            free(sub);
            sub=NULL;
            return NULL;
        }
    }
    else
    {
        free(sub->location);
        sub->location=NULL;
        free(sub);
        sub=NULL;
        printf("\nERROR ! Unexpected command.%d\n", operation);
        return NULL;
    }

    return sub;
}


struct sub_request * creat_buffer_sub_request(struct ssd_info * ssd,unsigned int lpn,int size,unsigned int state,struct request * req,unsigned int operation, unsigned int target_page_type, unsigned int raidID)
{
    struct sub_request* sub=NULL,* sub_r=NULL;
    struct channel_info * p_ch=NULL;
    struct local * loc=NULL;
    unsigned int flag=0;
    int update = 0;

    sub = (struct sub_request*)malloc(sizeof(struct sub_request));                        /* Allocate the subrequest. */
    alloc_assert(sub,"sub_request");
    memset(sub,0, sizeof(struct sub_request));

    if(sub==NULL)
    {
        return NULL;
    }
    sub->location=NULL;
    sub->next_node=NULL;
    sub->next_subs=NULL;
    sub->update=NULL;
    sub->readXorFlag = 0;
    sub->target_page_type = target_page_type;
    sub->readRaidLpn = 0;
    sub->req = req;
    sub->raidNUM = raidID;
    /* Parity reads use the stripe location, while data reads use the LPN mapping. */
    if(operation == READ && lpn == ssd->stripe.checkLpn){
        // Initialize the parity read.
        // Look up parity through the stripe because all stripes share the parity LPN.
        loc=(struct local *)malloc(sizeof(struct local));
        alloc_assert(loc,"location");
        memset(loc,0, sizeof(struct local));

        loc->channel = ssd->trip2Page[raidID].location->channel;
        loc->chip = ssd->trip2Page[raidID].location->chip;
        loc->plane = ssd->trip2Page[raidID].location->plane;
        loc->die = ssd->trip2Page[raidID].location->die;
        loc->block = ssd->trip2Page[raidID].location->block;
        loc->page = ssd->trip2Page[raidID].location->page;

        sub->location=loc;
        sub->begin_time = ssd->current_time;
        sub->current_state = SR_WAIT;
        sub->current_time=MAX_INT64;
        sub->next_state = SR_R_C_A_TRANSFER;

        sub->lpn = lpn;
        sub->size= size;
        sub->current_time=ssd->current_time;
        sub->begin_time = ssd->current_time;

        p_ch = &ssd->channel_head[loc->channel];
        sub->ppn = find_ppn(ssd, loc->channel, loc->chip, loc->die, loc->plane, loc->block, loc->page);
        sub->operation = READ;
        sub->state=(ssd->dram->map->map_entry[lpn].state&0x7fffffff);
        // Append the read to the channel's read queue.
        if(p_ch->subs_r_tail!=NULL){
            p_ch->subs_r_tail->next_node=sub;
            p_ch->subs_r_tail=sub;
        }else{
            p_ch->subs_r_head=sub;
            p_ch->subs_r_tail=sub;
        }
        p_ch->read_queue_length++;

    }
    else if (operation == READ){
        // Use the data page's LPN-to-PPN mapping to find its location.
        loc = find_location(ssd,ssd->dram->map->map_entry[lpn].pn);
        ssd->read2++;
        sub->location=loc;
        sub->begin_time = ssd->current_time;
        sub->current_state = SR_WAIT;
        sub->current_time=MAX_INT64;
        sub->next_state = SR_R_C_A_TRANSFER;
        sub->next_state_predict_time=MAX_INT64;
        sub->lpn = lpn;
        sub->size=size;

        p_ch = &ssd->channel_head[loc->channel];
        sub->ppn = ssd->dram->map->map_entry[lpn].pn;
        sub->operation = READ;
        sub->state=(ssd->dram->map->map_entry[lpn].state&0x7fffffff);
        sub_r=p_ch->subs_r_head;
        flag=0;// Duplicate-read detection is disabled here.

        if (flag==0){	// Queue the read when it has no coalesced request.
            int i = 0;
            if(ssd->dram->map->map_entry[lpn].state == 0){// Handle a read with no mapped sectors.
                for(i = 0; i < ssd->stripe.all; ++i){
                    if(ssd->stripe.req[i].lpn == lpn && ssd->stripe.req[i].state != 0){
                        sub->current_state = SR_R_DATA_TRANSFER;
                        sub->current_time=ssd->current_time;
                        sub->next_state = SR_COMPLETE;
                        sub->next_state_predict_time=ssd->current_time+1000;
                        sub->complete_time=ssd->current_time+1000;
                        break;
                    }
                }
            }
            // Append reads that still need flash service.
            if(sub->current_state != SR_R_DATA_TRANSFER){
                if(p_ch->subs_r_tail!=NULL)
                {
                    p_ch->subs_r_tail->next_node=sub;
                    p_ch->subs_r_tail=sub;
                }
                else
                {
                    p_ch->subs_r_head=sub;
                    p_ch->subs_r_tail=sub;
                }
                p_ch->read_queue_length++;
            }
        }
        else
        {
            sub->current_state = SR_R_DATA_TRANSFER;
            sub->current_time=ssd->current_time;
            sub->next_state = SR_COMPLETE;
            sub->next_state_predict_time=ssd->current_time+1000;
            sub->complete_time=ssd->current_time+1000;
        }
    }
        /* Create a write subrequest. */
    else if(operation == WRITE)
    {
        /*add by winks*/
        unsigned long offset_map_write_block;
        unsigned int pos_map_write_block;
        static unsigned int write_request_count = 0;
        /*end add by winks*/
        if(sub->raidNUM == 0)
            abort();
// Prepend the subrequest to its parent request's list.
        if(req != NULL){
            sub->next_subs = req->subs;
            req->subs = sub;
            req->all++;
            req->now++;
        }
        sub->ppn=0;
        sub->operation = WRITE;
        sub->location=(struct local *)malloc(sizeof(struct local));
        alloc_assert(sub->location,"sub->location");
        memset(sub->location,0, sizeof(struct local));
        ssd->page2Trip[lpn] = sub->raidNUM;
        sub->current_state=SR_WAIT;
        sub->current_time=ssd->current_time;
        sub->lpn=lpn;
        sub->size=size;
        sub->state=state;
        sub->begin_time=ssd->current_time;
        /*add by winks*/

        sub->write_freqently = 0;
        sub->ppn = 0;

        if(lpn == ssd->stripe.checkLpn){
            if(ssd->trip2Page[sub->raidNUM].PChannel != -1){
                sub->location->channel = ssd->trip2Page[sub->raidNUM].PChannel;
                sub->location->chip = ssd->trip2Page[sub->raidNUM].PChip;
                update = 1;
            }
        }else if(ssd->dram->map->map_entry[lpn].state==0){
            int a = ssd->page2Channel[lpn];
            if(ssd->page2Channel[lpn] != -1){
                sub->location->channel = ssd->page2Channel[lpn];
                sub->location->chip = ssd->page2Chip[lpn];
                update = 1;
            }
        }
        if(update == 0){
            /*end add by winks*/
            if (allocate_buffer_sub_location(ssd ,sub)==ERROR)
            {
                free(sub->location);
                sub->location=NULL;
                free(sub);
                sub=NULL;
                return NULL;
            }
        }
    }
    else
    {
        free(sub->location);
        sub->location=NULL;
        free(sub);
        sub=NULL;
        printf("\nERROR ! Unexpected command.%d\n", operation);
        return NULL;
    }

    return sub;
}

struct sub_request * creat_write_sub_for_new_stripe(struct ssd_info * ssd,unsigned int lpn,int size,unsigned int state,struct request * req,unsigned int operation, unsigned int target_page_type)
{
    struct sub_request* sub=NULL,* sub_r=NULL;
    struct channel_info * p_ch=NULL;
    struct local * loc=NULL;
    unsigned int flag=0;
    int update = 0;

    sub = (struct sub_request*)malloc(sizeof(struct sub_request));                        /* Allocate the subrequest. */
    alloc_assert(sub,"sub_request");
    memset(sub,0, sizeof(struct sub_request));

    if(sub==NULL)
    {
        return NULL;
    }
    sub->location=NULL;
    sub->next_node=NULL;
    sub->next_subs=NULL;
    sub->update=NULL;
    sub->readXorFlag = 0;
    sub->target_page_type = target_page_type;
    sub->readRaidLpn = 0;
    sub->req = req;
//    sub->raidNUM = raidID;
    // Attach the read subrequest to its parent request.
    if(req!=NULL && req->operation == READ)
    {
        sub->next_subs = req->subs;
        req->subs = sub;
    }
    /* Parity reads use the stripe location, while data reads use the LPN mapping. */
        /* Create a write subrequest. */
    if(operation == WRITE)
    {
        /*add by winks*/
        unsigned long offset_map_write_block;
        unsigned int pos_map_write_block;
        static unsigned int write_request_count = 0;
        /*end add by winks*/
// Prepend the subrequest to its parent request's list.
        sub->next_subs = req->subs;
        req->subs = sub;
        req->now++;
        req->all++;
        sub->ppn=0;
        sub->operation = WRITE;
        sub->location=(struct local *)malloc(sizeof(struct local));
        alloc_assert(sub->location,"sub->location");
        memset(sub->location,0, sizeof(struct local));
//        ssd->page2Trip[lpn] = sub->raidNUM;
        sub->sub_id = ssd->sub_ID++;
        sub->current_state=SR_WAIT;
        sub->current_time=ssd->current_time;
        sub->lpn=lpn;
        sub->size=size;
        sub->state=state;
        sub->begin_time=ssd->current_time;
        /*add by winks*/

        sub->write_freqently = 0;
        sub->ppn = 0;
        sub->new_write_last_sub = 0;

    }

    return sub;
}

struct sub_request * distribute_sub_request(struct ssd_info * ssd,int operation,struct request * req,struct sub_request *sub)
{
    sub->req = req;
    // Attach the read subrequest to its parent request.
    if(req!=NULL && req->operation == READ)
    {
        sub->next_subs = req->subs;
        req->subs = sub;
    }
    /* Parity reads use the stripe location, while data reads use the LPN mapping. */
        /* Create a write subrequest. */
    if(operation == WRITE)
    {
// Prepend the subrequest to its parent request's list.
        sub->next_subs = req->subs;
        req->subs = sub;
        req->now++;
        sub->current_state=SR_WAIT;


        /*end add by winks*/
        if (allocate_buffer_sub_location(ssd ,sub)==ERROR)
        {
            free(sub->location);
            sub->location=NULL;
            free(sub);
            sub=NULL;
            return NULL;
        }
    }
    else
    {
        free(sub->location);
        sub->location=NULL;
        free(sub);
        sub=NULL;
        printf("\nERROR ! Unexpected command.%d\n", operation);
        return NULL;
    }

    return sub;
}


struct sub_request * init_sub_request(struct ssd_info * ssd,unsigned int lpn,int size,unsigned int state,struct request * req,unsigned int operation, unsigned int target_page_type, unsigned int raidID)
{
	struct sub_request* sub=NULL,* sub_r=NULL;
	struct channel_info * p_ch=NULL;
	struct local * loc=NULL;
	unsigned int flag=0;

	sub = (struct sub_request*)malloc(sizeof(struct sub_request));                        /* Allocate the subrequest. */
	alloc_assert(sub,"sub_request");
	memset(sub,0, sizeof(struct sub_request));

	if(sub==NULL)
	{
		return NULL;
	}
	sub->location=NULL;
	sub->raidNUM = raidID;

	if(operation == WRITE)
	{    
		/*add by winks*/
		unsigned long offset_map_write_block;
		unsigned int pos_map_write_block;
		static unsigned int write_request_count = 0;
		/*end add by winks*/
		if(sub->raidNUM == 0)
			abort();
		sub->location=(struct local *)malloc(sizeof(struct local));
		alloc_assert(sub->location,"sub->location");
		memset(sub->location,0, sizeof(struct local));
		sub->lpn=lpn;
		sub->size=size;
		sub->state=state;

        if (init_allocate_location(ssd ,sub)==ERROR)
        {
            free(sub->location);
            sub->location=NULL;
            free(sub);
            sub=NULL;
            return NULL;
        }
	}
	else
	{
		free(sub->location);
		sub->location=NULL;
		free(sub);
		sub=NULL;
		printf("\nERROR ! Unexpected command.%d\n", operation);
		return NULL;
	}
	return sub;
}

/* Find the queued read whose PPN is in a plane's address register on the specified
 * die. */
struct sub_request * find_read_sub_request(struct ssd_info * ssd, unsigned int channel, unsigned int chip, unsigned int die)
{
	unsigned int plane=0;
	unsigned int address_ppn=0;
	struct sub_request *sub=NULL,* p=NULL;

	for(plane=0;plane<ssd->parameter->plane_die;plane++)
	{
		address_ppn=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].add_reg_ppn;
		if(address_ppn!=-1)
		{
			sub=ssd->channel_head[channel].subs_r_head;
			if(sub->ppn==address_ppn && sub->current_state == SR_R_READ)
			{
				if(sub->next_node==NULL)
				{
					ssd->channel_head[channel].subs_r_head=NULL;
					ssd->channel_head[channel].subs_r_tail=NULL;
				}
				ssd->channel_head[channel].subs_r_head=sub->next_node;
                ssd->channel_head[channel].read_queue_length--;
			}
			while((sub->ppn!=address_ppn || sub->current_state != SR_R_READ)&&(sub->next_node!=NULL))
			{
				if(sub->next_node->ppn==address_ppn && sub->next_node->current_state == SR_R_READ)
				{
					p=sub->next_node;
					if(p->next_node==NULL)
					{
						sub->next_node=NULL;
						ssd->channel_head[channel].subs_r_tail=sub;
					}
					else
					{
						sub->next_node=p->next_node;
					}
					sub=p;
                    ssd->channel_head[channel].read_queue_length--;
					break;
				}
				sub=sub->next_node;
			}
			if(sub->ppn==address_ppn && sub->current_state == SR_R_READ)
			{
				sub->next_node=NULL;
				return sub;
			}
			else 
			{
				abort();
				return NULL;
			}
		}
	}
	return NULL;
}

/* Select an eligible write from the global queue for fully dynamic allocation or from
 * the channel queue otherwise. */
struct sub_request * find_write_sub_request(struct ssd_info * ssd, unsigned int channel)
{
	struct sub_request * sub=NULL,* p=NULL;
	if ((ssd->parameter->allocation_scheme==0)&&(ssd->parameter->dynamic_allocation==0))    /* Search the SSD-wide write queue for fully dynamic placement. */
	{
		sub=ssd->subs_w_head;
		while(sub!=NULL)        							
		{
			if(sub->current_state==SR_WAIT)								
			{
				if (sub->update!=NULL)                                                      /* Check the write's update-read dependency. */
				{
					if ((sub->update->current_state==SR_COMPLETE)||((sub->update->next_state==SR_COMPLETE)&&(sub->update->next_state_predict_time<=ssd->current_time)))   // The dependency must have completed by the current simulation time.
					{
						break;
					}
				} 
				else
				{
					break;
				}						
			}
			p=sub;
			sub=sub->next_node;							
		}

		if (sub==NULL)                                                                      /* The search reached the end of the queue. */
		{
			return NULL;
		}

		if (sub!=ssd->subs_w_head)
		{
			if (sub!=ssd->subs_w_tail)
			{
				p->next_node=sub->next_node;
			}
			else
			{
				ssd->subs_w_tail=p;
				ssd->subs_w_tail->next_node=NULL;
			}
		} 
		else
		{
			if (sub->next_node!=NULL)
			{
				ssd->subs_w_head=sub->next_node;
			} 
			else
			{
				ssd->subs_w_head=NULL;
				ssd->subs_w_tail=NULL;
			}
		}
		sub->next_node=NULL;
		if (ssd->channel_head[channel].subs_w_tail!=NULL)
		{
			ssd->channel_head[channel].subs_w_tail->next_node=sub;
			ssd->channel_head[channel].subs_w_tail=sub;
		} 
		else
		{
			ssd->channel_head[channel].subs_w_tail=sub;
			ssd->channel_head[channel].subs_w_head=sub;
		}
        ssd->channel_head[channel].write_queue_length++;
	}
	/* With a preassigned channel, search that channel's write queue. */
	else            
	{
		sub=ssd->channel_head[channel].subs_w_head;
		while(sub!=NULL)        						
		{
			if(sub->current_state==SR_WAIT)								
			{
				if (sub->update!=NULL)    
				{
					if ((sub->update->current_state==SR_COMPLETE)||((sub->update->next_state==SR_COMPLETE)&&(sub->update->next_state_predict_time<=ssd->current_time)))   // The dependency must have completed by the current simulation time.
					{
						break;
					}
				} 
				else
				{
					break;
				}						
			}
			p=sub;
			sub=sub->next_node;							
		}

		if (sub==NULL)
		{
			return NULL;
		}
	}
	
	return sub;
}

/* Find a ready write on this channel for RAID dynamic placement mode 2. */
struct sub_request * find_write_sub_request_raid(struct ssd_info * ssd, unsigned int channel, unsigned int chip)
{
	struct sub_request * sub=NULL,* p=NULL, *ret = NULL;
	unsigned char emergency = 0;
    // Start at the channel's write-queue head.
	sub=ssd->channel_head[channel].subs_w_head;
	while(sub!=NULL)
	{
        /* Select a waiting write on this chip once its dependent read, if any, has completed. */
        if(sub->current_state==SR_WAIT && sub->location->chip==chip)
            // The write must be assigned to the chip selected by the token.
		{
			if (sub->update!=NULL)
			{
				if ((sub->update->current_state==SR_COMPLETE)||((sub->update->next_state==SR_COMPLETE)&&(sub->update->next_state_predict_time<=ssd->current_time)))   // The dependency must have completed by the current simulation time.
				{
					return sub;
				}
			}
			else
			{
				return sub;
			}
		}
		p=sub;
		sub=sub->next_node;	// Continue scanning the channel queue.
	}

	if (ret==NULL)
	{
		return NULL;
	}
	return ret;
}


/******************************************************
* SR_COMPLETE
*******************************************************/
Status services_2_r_cmd_trans_and_complete(struct ssd_info * ssd)
{
	unsigned int i=0;
	struct sub_request * sub=NULL, * p=NULL;
	for(i=0;i<ssd->parameter->channel_number;i++)
	{
		sub=ssd->channel_head[i].subs_r_head;
		while(sub!=NULL)
		{
			if(sub->current_state==SR_R_C_A_TRANSFER)   // Handle completion of the read command/address transfer.
			{
				if(sub->next_state_predict_time<=ssd->current_time)
				{
					go_one_step(ssd, sub,NULL, SR_R_READ,NORMAL);
				}
			}
            // Remove a completed read from the queue.
			else if((sub->current_state==SR_COMPLETE)||((sub->next_state==SR_COMPLETE)&&(sub->next_state_predict_time<=ssd->current_time)))					
			{
                /* if the request is completed, we delete it from read queue*/
                //
				if(sub!=ssd->channel_head[i].subs_r_head)
				{		
					p->next_node=sub->next_node;
                    // The completed read is the tail but has a predecessor.
					if(sub == ssd->channel_head[i].subs_r_tail){
						ssd->channel_head[i].subs_r_tail = sub;
					}						
				}			 
				else					
				{	// Remove the read at the head of the queue.
					if (ssd->channel_head[i].subs_r_head!=ssd->channel_head[i].subs_r_tail)
					{
						ssd->channel_head[i].subs_r_head=sub->next_node;
					} 
					else// Clear both links when removing the only read.
					{
						ssd->channel_head[i].subs_r_head=NULL;
						ssd->channel_head[i].subs_r_tail=NULL;
					}							
				}
                ssd->channel_head[i].read_queue_length--;
			}
			p=sub;
			sub=sub->next_node;
		}
	}
	
	return SUCCESS;
}

/* Transfer data from a waiting chip, or one whose data-transfer state is now due. */
Status services_2_r_data_trans(struct ssd_info * ssd,unsigned int channel,unsigned int * channel_busy_flag, unsigned int * change_current_time_flag)
{
	int chip=0;
	unsigned int die=0,plane=0,address_ppn=0,die1=0;
	struct sub_request * sub=NULL, * p=NULL,*sub1=NULL;
	struct sub_request * sub_twoplane_one=NULL, * sub_twoplane_two=NULL;
	struct sub_request * sub_interleave_one=NULL, * sub_interleave_two=NULL;
	for(chip=0;chip<ssd->channel_head[channel].chip;chip++)           			    
	{				       		      
			if((ssd->channel_head[channel].chip_head[chip].current_state==CHIP_WAIT)||((ssd->channel_head[channel].chip_head[chip].next_state==CHIP_DATA_TRANSFER)&&
				(ssd->channel_head[channel].chip_head[chip].next_state_predict_time<=ssd->current_time)))					       					
			{
				for(die=0;die<ssd->parameter->die_chip;die++)
				{
					sub=find_read_sub_request(ssd,channel,chip,die);
					if(sub!=NULL)
					{
						break;
					}
				}

				if(sub==NULL)
				{
					continue;
				}

				if(((ssd->parameter->advanced_commands&AD_TWOPLANE_READ)==AD_TWOPLANE_READ)||((ssd->parameter->advanced_commands&AD_INTERLEAVE)==AD_INTERLEAVE))
				{
					if ((ssd->parameter->advanced_commands&AD_TWOPLANE_READ)==AD_TWOPLANE_READ)     /* Look for a two-plane read on the same die. */
					{
						sub_twoplane_one=sub;
						sub_twoplane_two=NULL;                                                      
						                                                                            /* Clear the first plane's address register before searching for the partner. */
						ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[sub->location->plane].add_reg_ppn=-1;
						sub_twoplane_two=find_read_sub_request(ssd,channel,chip,die);               /* Look for the second read on this channel, chip and die. */
						
						/* Use a normal transfer for one read or a two-plane transfer for a pair. */
						if (sub_twoplane_two==NULL)
						{
							go_one_step(ssd, sub_twoplane_one,NULL, SR_R_DATA_TRANSFER,NORMAL);   
							*change_current_time_flag=0;   
							*channel_busy_flag=1;

						}
						else
						{
							go_one_step(ssd, sub_twoplane_one,sub_twoplane_two, SR_R_DATA_TRANSFER,TWO_PLANE);
							*change_current_time_flag=0;  
							*channel_busy_flag=1;

						}
					} 
					else if ((ssd->parameter->advanced_commands&AD_INTERLEAVE)==AD_INTERLEAVE)      /* Look for an interleaved read on another die of the chip. */
					{
						sub_interleave_one=sub;
						sub_interleave_two=NULL;
						ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[sub->location->plane].add_reg_ppn=-1;
						
						for(die1=0;die1<ssd->parameter->die_chip;die1++)
						{	
							if(die1!=die)
							{
								sub_interleave_two=find_read_sub_request(ssd,channel,chip,die1);    /* Search the other die for a ready read. */
								if(sub_interleave_two!=NULL)
								{
									break;
								}
							}
						}	
						if (sub_interleave_two==NULL)
						{
							go_one_step(ssd, sub_interleave_one,NULL, SR_R_DATA_TRANSFER,NORMAL);

							*change_current_time_flag=0;  
							*channel_busy_flag=1;

						}
						else
						{
							go_one_step(ssd, sub_twoplane_one,sub_interleave_two, SR_R_DATA_TRANSFER,INTERLEAVE);
												
							*change_current_time_flag=0;   
							*channel_busy_flag=1;
							
						}
					}
				}
				else   // Use the normal single-read command.
				{
					go_one_step(ssd, sub,NULL, SR_R_DATA_TRANSFER,NORMAL);
					*change_current_time_flag=0;  
					*channel_busy_flag=1;
				}
				break;
			}		
			
		if(*channel_busy_flag==1)
		{
			break;
		}
	}		
	return SUCCESS;
}


/* Issue read commands for waiting subrequests. */
int services_2_r_wait(struct ssd_info * ssd,unsigned int channel,unsigned int * channel_busy_flag, unsigned int * change_current_time_flag)
{
	unsigned int plane=0,address_ppn=0;
	struct sub_request * sub=NULL, * p=NULL;
	struct sub_request * sub_twoplane_one=NULL, * sub_twoplane_two=NULL;
	struct sub_request * sub_interleave_one=NULL, * sub_interleave_two=NULL;
	int bet_temp;
	struct gc_operation *gc_node;
	struct local *  location=NULL;
	unsigned int block,active_block,transfer_size,free_page,page_move_count=0;//gc
	unsigned int i=0;
	int block_plane=0,block_die=0,block_chip=0,block_channel=0;
	int wl_channel,wl_chip,wl_die,wl_plane,wl_block;
	unsigned int ppn;
	unsigned int hot_page_count=0;
	unsigned int valid_page_count=0;
	int count=0;
	
	sub=ssd->channel_head[channel].subs_r_head;

	
	if ((ssd->parameter->advanced_commands&AD_TWOPLANE_READ)==AD_TWOPLANE_READ)         /*to find whether there are two sub request can be served by two plane operation*/
	{
		sub_twoplane_one=NULL;
		sub_twoplane_two=NULL;                                                         
		                                                                                /* Search for two pages that can share a two-plane read. */
		find_interleave_twoplane_sub_request(ssd,channel,sub_twoplane_one,sub_twoplane_two,TWO_PLANE);

		if (sub_twoplane_two!=NULL)                                                     /* Issue a two-plane read for the pair. */
		{
			go_one_step(ssd, sub_twoplane_one,sub_twoplane_two, SR_R_C_A_TRANSFER,TWO_PLANE);
						
			*change_current_time_flag=0;
			*channel_busy_flag=1;                                                       /* Reserve the channel for this command. */
		} 
		else if((ssd->parameter->advanced_commands&AD_INTERLEAVE)!=AD_INTERLEAVE)       /* Without interleaving, issue a single read if no two-plane pair is available. */
		{
			while(sub!=NULL)                                                            /*if there are read requests in queue, send one of them to target die*/			
			{		
				if(sub->current_state==SR_WAIT)									
				{	                                                                    /* Issue a command for a waiting read when its chip is available. */
					if((ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].current_state==CHIP_IDLE)||((ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].next_state==CHIP_IDLE)&&
						(ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].next_state_predict_time<=ssd->current_time)))												
					{	
						go_one_step(ssd, sub,NULL, SR_R_C_A_TRANSFER,NORMAL);
									
						*change_current_time_flag=0;
						*channel_busy_flag=1;                                           /* Reserve the channel for this command. */
						break;										
					}	
					else
					{
						                                                                /* Leave the read queued while its target is busy. */
					}
				}						
				sub=sub->next_node;								
			}
		}
	} 
	if ((ssd->parameter->advanced_commands&AD_INTERLEAVE)==AD_INTERLEAVE)               /*to find whether there are two sub request can be served by INTERLEAVE operation*/
	{
		sub_interleave_one=NULL;
		sub_interleave_two=NULL;
		find_interleave_twoplane_sub_request(ssd,channel,sub_interleave_one,sub_interleave_two,INTERLEAVE);
		
		if (sub_interleave_two!=NULL)                                                  /* Issue an interleaved read for the selected pair. */
		{

			go_one_step(ssd, sub_interleave_one,sub_interleave_two, SR_R_C_A_TRANSFER,INTERLEAVE);
						
			*change_current_time_flag=0;
			*channel_busy_flag=1;                                                      /* Reserve the channel for this command. */
		} 
		else                                                                           /* Fall back to a single eligible read. */
		{
			while(sub!=NULL)                                                           /*if there are read requests in queue, send one of them to target die*/			
			{		
				if(sub->current_state==SR_WAIT)									
				{	
					if((ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].current_state==CHIP_IDLE)||((ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].next_state==CHIP_IDLE)&&
						(ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].next_state_predict_time<=ssd->current_time)))												
					{	

						go_one_step(ssd, sub,NULL, SR_R_C_A_TRANSFER,NORMAL);
									
						*change_current_time_flag=0;
						*channel_busy_flag=1;                                          /* Reserve the channel for this command. */
						break;										
					}	
					else
					{
						                                                               /* Leave the read queued while its target is busy. */
					}
				}						
				sub=sub->next_node;								
			}
		}
	}

	/* Use ordinary reads when neither advanced read mode is enabled. */
	if (((ssd->parameter->advanced_commands&AD_INTERLEAVE)!=AD_INTERLEAVE)&&((ssd->parameter->advanced_commands&AD_TWOPLANE_READ)!=AD_TWOPLANE_READ))
	{
		while(sub!=NULL)                                                               /*if there are read requests in queue, send one of them to target chip*/			
		{		
			if(sub->current_state==SR_WAIT)									
			{	                                                                       
				if((ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].current_state==CHIP_IDLE)||((ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].next_state==CHIP_IDLE)&&
					(ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].next_state_predict_time<=ssd->current_time)))												
				{
					ssd->channel_head[sub->location->channel].chip_head[sub->location->chip].die_head[sub->location->die].plane_head[sub->location->plane].blk_head[sub->location->block].read_count++;

					ssd->read4++;
					go_one_step(ssd, sub,NULL, SR_R_C_A_TRANSFER,NORMAL);
							
					ssd->chipWrite[sub->location->channel * ssd->parameter->chip_channel[0] + sub->location->chip]++;
					
					*change_current_time_flag=0;
					*channel_busy_flag=1;                                              /* Reserve the channel for this command. */
					break;										
				}	
				else
				{
					                                                                   /* Leave the read queued while its target is busy. */
				}
			}						
			sub=sub->next_node;								
		}
	}

	return SUCCESS;
}

/* Remove a serviced write from the channel's write queue. */
int delete_w_sub_request(struct ssd_info * ssd, unsigned int channel, struct sub_request * sub )
{
	struct sub_request * p=NULL;
	if (sub==ssd->channel_head[channel].subs_w_head)                                   /* Handle removal of the write-queue head. */
	{
		if (ssd->channel_head[channel].subs_w_head!=ssd->channel_head[channel].subs_w_tail)
		{
			ssd->channel_head[channel].subs_w_head=sub->next_node;
		} 
		else
		{
			ssd->channel_head[channel].subs_w_head=NULL;
			ssd->channel_head[channel].subs_w_tail=NULL;
		}
	}
	else
	{
		p=ssd->channel_head[channel].subs_w_head;
		while(p->next_node !=sub)
		{
			p=p->next_node;
		}

		if (sub->next_node!=NULL)
		{
			p->next_node=sub->next_node;
		} 
		else
		{
			p->next_node=NULL;
			ssd->channel_head[channel].subs_w_tail=p;
		}
	}
    ssd->channel_head[channel].write_queue_length--;
	return SUCCESS;	
}

/* Model an update write using NAND copyback when the page addresses permit it. */
Status copy_back(struct ssd_info * ssd, unsigned int channel, unsigned int chip, unsigned int die,struct sub_request * sub)
{
	int old_ppn=-1, new_ppn=-1;
	long long time=0;
	if (ssd->parameter->greed_CB_ad==1)                                               /* Use greedy copyback placement. */
	{
		old_ppn=-1;
		if (ssd->dram->map->map_entry[sub->lpn].state!=0)                             /* A mapped page can require copyback with new input data. */
		{
			if ((sub->state&ssd->dram->map->map_entry[sub->lpn].state)==ssd->dram->map->map_entry[sub->lpn].state)       
			{
				sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;	
			} 
			else
			{
				sub->next_state_predict_time=ssd->current_time+19*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
				ssd->copy_back_count++;
				ssd->read_count++;
				ssd->update_read_count++;
				old_ppn=ssd->dram->map->map_entry[sub->lpn].pn;                       /* Remember the old PPN for the copyback parity check. */
			}															
		} 
		else
		{
			sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		}
		sub->complete_time=sub->next_state_predict_time;		
		time=sub->complete_time;

		get_ppn(ssd,sub->location->channel,sub->location->chip,sub->location->die,sub->location->plane,sub);

		if (old_ppn!=-1)                                                              /* Check whether the old and new page numbers permit copyback. */
		{
			new_ppn=ssd->dram->map->map_entry[sub->lpn].pn;
			while (old_ppn%2!=new_ppn%2)                                              /* Skip destination pages until their parity matches the source page. */
			{
				get_ppn(ssd,sub->location->channel,sub->location->chip,sub->location->die,sub->location->plane,sub);
				ssd->program_count--;
				ssd->write_flash_count--;
				ssd->waste_page_count++;
				new_ppn=ssd->dram->map->map_entry[sub->lpn].pn;
			}
		}
	} 
	else                                                                              /* Use the non-greedy copyback policy. */
	{
		if (ssd->dram->map->map_entry[sub->lpn].state!=0)
		{
			if ((sub->state&ssd->dram->map->map_entry[sub->lpn].state)==ssd->dram->map->map_entry[sub->lpn].state)        
			{
				sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
				get_ppn(ssd,sub->location->channel,sub->location->chip,sub->location->die,sub->location->plane,sub);
			} 
			else
			{
				old_ppn=ssd->dram->map->map_entry[sub->lpn].pn;                       /* Remember the old PPN for the copyback parity check. */
				get_ppn(ssd,sub->location->channel,sub->location->chip,sub->location->die,sub->location->plane,sub);
				new_ppn=ssd->dram->map->map_entry[sub->lpn].pn;
				if (old_ppn%2==new_ppn%2)
				{
					ssd->copy_back_count++;
					sub->next_state_predict_time=ssd->current_time+19*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
				} 
				else
				{
					sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+(size(ssd->dram->map->map_entry[sub->lpn].state))*ssd->parameter->time_characteristics.tRC+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
				}
				ssd->read_count++;
				//ssd->read2++;
				ssd->update_read_count++;
			}
		} 
		else
		{
			sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
			get_ppn(ssd,sub->location->channel,sub->location->chip,sub->location->die,sub->location->plane,sub);
		}
		sub->complete_time=sub->next_state_predict_time;		
		time=sub->complete_time;
	}
    
	/* Schedule channel transfer and chip programming for the copyback write. */
	ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
	ssd->channel_head[channel].current_time=ssd->current_time;										
	ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
	ssd->channel_head[channel].next_state_predict_time=time;

	ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
	ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
	ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;
	//ssd->channel_head[channel].chip_head[chip].next_state_predict_time=time+ssd->parameter->time_characteristics.tPROG;
	if (new_ppn%2 == 0)
		{
			ssd->channel_head[channel].chip_head[chip].next_state_predict_time=time+ssd->parameter->time_characteristics.tPROG_L;
			//printf("LSB programming\n");
		}
	else
		{
			ssd->channel_head[channel].chip_head[chip].next_state_predict_time=time+ssd->parameter->time_characteristics.tPROG_M;
			//printf("MSB programming\n");
		}
	
	return SUCCESS;
}

/* Model a write to a statically assigned flash location. */
Status static_write(struct ssd_info * ssd, unsigned int channel,unsigned int chip, unsigned int die,struct sub_request * sub)
{
	long long time=0;
	if (ssd->dram->map->map_entry[sub->lpn].state!=0)                                    /* Check whether the logical page already has a mapping. */
	{
		if ((sub->state&ssd->dram->map->map_entry[sub->lpn].state)==ssd->dram->map->map_entry[sub->lpn].state)   /* The write covers every previously valid sector. */
		{
			sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		} 
		else
		{
			sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+(size((ssd->dram->map->map_entry[sub->lpn].state^sub->state)))*ssd->parameter->time_characteristics.tRC+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
			ssd->read_count++;
			ssd->update_read_count++;
		}
	} 
	else
	{
		sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
	}
	sub->complete_time=sub->next_state_predict_time;		
	time=sub->complete_time;

	get_ppn(ssd,sub->location->channel,sub->location->chip,sub->location->die,sub->location->plane,sub);

    /* Schedule channel transfer and chip programming for the copyback write. */
	ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
	ssd->channel_head[channel].current_time=ssd->current_time;										
	ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
	ssd->channel_head[channel].next_state_predict_time=time;

	ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
	ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
	ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;
	//**************************************************************
	int new_ppn;
	new_ppn=ssd->dram->map->map_entry[sub->lpn].pn;
	//ssd->channel_head[channel].chip_head[chip].next_state_predict_time=time+ssd->parameter->time_characteristics.tPROG;
	if (new_ppn%2 == 0)
		{
			ssd->channel_head[channel].chip_head[chip].next_state_predict_time=time+ssd->parameter->time_characteristics.tPROG_L;
			//printf("LSB programming\n");
		}
	else
		{
			ssd->channel_head[channel].chip_head[chip].next_state_predict_time=time+ssd->parameter->time_characteristics.tPROG_M;
			//printf("MSB programming\n");
		}
	//****************************************************************
	return SUCCESS;
}

/* Schedule pending writes, including RAID writes. */
Status services_2_write(struct ssd_info * ssd,unsigned int channel,unsigned int * channel_busy_flag, unsigned int * change_current_time_flag)
{
	int j=0,chip=0;
	unsigned int k=0;
	unsigned int  old_ppn=0,new_ppn=0;
	unsigned int chip_token=0,die_token=0,plane_token=0,address_ppn=0;
	unsigned int  die=0,plane=0;
	long long time=0;
	struct sub_request * sub=NULL, * p=NULL;
	struct sub_request * sub_twoplane_one=NULL, * sub_twoplane_two=NULL;
	struct sub_request * sub_interleave_one=NULL, * sub_interleave_two=NULL;
    struct local * location=NULL;
	/* Check both the channel's writes and the global dynamic-placement queue. */
	if((ssd->channel_head[channel].subs_w_head!=NULL)||(ssd->subs_w_head!=NULL))      
	{
		if (ssd->parameter->allocation_scheme==0)     // Use dynamic placement.
		{
			for(j=0;j<ssd->channel_head[channel].chip;j++)					
			{
				if((ssd->channel_head[channel].subs_w_head==NULL)&&(ssd->subs_w_head==NULL)) 
				{
					break;
				}
				
				chip_token=ssd->channel_head[channel].token;// Start with the chip selected by the channel token.

				if (*channel_busy_flag==0)// Schedule only while the channel is available.
				{
					if((ssd->channel_head[channel].chip_head[chip_token].current_state==CHIP_IDLE)||((ssd->channel_head[channel].chip_head[chip_token].next_state==CHIP_IDLE)&&(ssd->channel_head[channel].chip_head[chip_token].next_state_predict_time<=ssd->current_time)))				
					{// The chip is available for a write.
							if((ssd->channel_head[channel].subs_w_head==NULL)&&(ssd->subs_w_head==NULL)) 
							{
								break;
							}
                            // Read the chip's current die token.
							die_token=ssd->channel_head[channel].chip_head[chip_token].token;

							if (((ssd->parameter->advanced_commands&AD_INTERLEAVE)!=AD_INTERLEAVE)&&((ssd->parameter->advanced_commands&AD_TWOPLANE)!=AD_TWOPLANE))       //can't use advanced commands
							{
								if(ssd->parameter->dynamic_allocation == 2)
                                    // Select a RAID write that is ready on this chip.
									sub = find_write_sub_request_raid(ssd,channel, chip_token);
								else
									sub=find_write_sub_request(ssd,channel);

								if(sub==NULL)
								{
									if(ssd->parameter->dynamic_allocation == 2){
                                        // Advance the chip token.
										ssd->channel_head[channel].token=(ssd->channel_head[channel].token+1)%ssd->parameter->chip_channel[channel];
										continue;
									}else
										break;
								}

								if(sub->current_state==SR_WAIT)
								{
                                    // Read the die's current plane token.
									plane_token=ssd->channel_head[channel].chip_head[chip_token].die_head[die_token].token;
                                    get_ppn(ssd,channel,chip_token,die_token,plane_token,sub);
                                    // Advance the plane token.
									ssd->channel_head[channel].chip_head[chip_token].die_head[die_token].token=(ssd->channel_head[channel].chip_head[chip_token].die_head[die_token].token+1)%ssd->parameter->plane_die;
									*change_current_time_flag=0;

									if(ssd->parameter->ad_priority2==0)
									{
										ssd->real_time_subreq--;
									}
                                    // Schedule the normal write transfer.
                                    go_one_step(ssd,sub,NULL,SR_W_TRANSFER,NORMAL);

									delete_w_sub_request(ssd,channel,sub);
						
									*channel_busy_flag=1;
									/* Advance the die and chip tokens after placement. */
									ssd->channel_head[channel].chip_head[chip_token].token=(ssd->channel_head[channel].chip_head[chip_token].token+1)%ssd->parameter->die_chip;
									ssd->channel_head[channel].token=(ssd->channel_head[channel].token+1)%ssd->parameter->chip_channel[channel];
									break;
								}
							} 
							else        /*use advanced commands*/
							{
								if (dynamic_advanced_process(ssd,channel,chip_token)==NULL)
								{
									*channel_busy_flag=0;
								}
								else
								{
									*channel_busy_flag=1;                                 /* Mark the channel busy. */
                                    ssd->channel_head[channel].chip_head[chip_token].token=(ssd->channel_head[channel].chip_head[chip_token].token+1)%ssd->parameter->die_chip;
                                    ssd->channel_head[channel].token=(ssd->channel_head[channel].token+1)%ssd->parameter->chip_channel[channel];
									break;
								}
							}	
						// Advance the die token.
						ssd->channel_head[channel].chip_head[chip_token].token=(ssd->channel_head[channel].chip_head[chip_token].token+1)%ssd->parameter->die_chip;
					}
				}
				// Advance the chip token.
				ssd->channel_head[channel].token=(ssd->channel_head[channel].token+1)%ssd->parameter->chip_channel[channel];
			}
		}
		else if(ssd->parameter->allocation_scheme==1)
		{
			for(chip=0;chip<ssd->channel_head[channel].chip;chip++)					
			{	
				if((ssd->channel_head[channel].chip_head[chip].current_state==CHIP_IDLE)||((ssd->channel_head[channel].chip_head[chip].next_state==CHIP_IDLE)&&(ssd->channel_head[channel].chip_head[chip].next_state_predict_time<=ssd->current_time)))				
				{		
					if(ssd->channel_head[channel].subs_w_head==NULL)
					{
						break;
					}
					if (*channel_busy_flag==0)
					{                                                            
							if (((ssd->parameter->advanced_commands&AD_INTERLEAVE)!=AD_INTERLEAVE)&&((ssd->parameter->advanced_commands&AD_TWOPLANE)!=AD_TWOPLANE))     /* Handle writes without interleaving or two-plane programming. */
							{
								for(die=0;die<ssd->channel_head[channel].chip_head[chip].die_num;die++)				
								{	
									if(ssd->channel_head[channel].subs_w_head==NULL)
									{
										break;
									}
									sub=ssd->channel_head[channel].subs_w_head;
									while (sub!=NULL)
									{
										if ((sub->current_state==SR_WAIT)&&(sub->location->channel==channel)&&(sub->location->chip==chip)&&(sub->location->die==die))      /* Find a waiting write assigned to this die. */
										{
											break;
										}
										sub=sub->next_node;
									}
									if (sub==NULL)
									{
										continue;
									}

									if(sub->current_state==SR_WAIT)
									{
										sub->current_time=ssd->current_time;
										sub->current_state=SR_W_TRANSFER;
										sub->next_state=SR_COMPLETE;

										if ((ssd->parameter->advanced_commands&AD_COPYBACK)==AD_COPYBACK)
										{
											copy_back(ssd, channel,chip, die,sub);      /* Service the write using copyback. */
											*change_current_time_flag=0;
										} 
										else
										{
											static_write(ssd, channel,chip, die,sub);   /* Service the write with the normal static-write path. */
											*change_current_time_flag=0;
										}
										
										delete_w_sub_request(ssd,channel,sub);
										*channel_busy_flag=1;
										break;
									}
								}
							} 
							else                                                        /* Schedule an advanced write command. */
							{
								if (dynamic_advanced_process(ssd,channel,chip)==NULL)
								{
									*channel_busy_flag=0;
								}
								else
								{
									*channel_busy_flag=1;                               /* Mark the channel busy. */
									break;
								}
							}	
						
					}
				}		
			}
		}			
	}
	return SUCCESS;	
}


/* Advance pending read and write subrequests through their states. */
struct ssd_info *process(struct ssd_info *ssd)
{
	int old_ppn=-1,flag_die=-1; 
	unsigned int i,chan,random_num;     
	unsigned int flag=0,new_write=0,chg_cur_time_flag=1,flag2=0,flag_gc=0;       
	int64_t time, channel_time=MAX_INT64;
	struct sub_request *sub;
    int pop_flag = 0;

#ifdef DEBUG
	printf("enter process,  current time:%lld\n",ssd->current_time);
#endif
	for(i=0;i<ssd->parameter->channel_number;i++)
	{          
		if((ssd->channel_head[i].subs_r_head==NULL)&&(ssd->channel_head[i].subs_w_head==NULL)&&(ssd->subs_w_head==NULL))
		{
			flag=1;
		}
		else
		{
			flag=0;
			break;
		}
	}
	if(flag==1) // don`t have read write quest
	{
		ssd->flag=1;
		
		if (ssd->gc_request>0)                                                            /* Check for pending garbage collection while the SSD is idle. */
		{
			gc(ssd,0,1);   // Start garbage collection when the SSD is idle.
		}
		
		return ssd;
	}
	else
	{
		ssd->flag=0;
	}
		
	time = ssd->current_time;
    // Advance read command transfers and retire completed reads before scheduling channels.
	services_2_r_cmd_trans_and_complete(ssd);

	random_num=ssd->program_count%ssd->parameter->channel_number;

    struct MinTwoIndices free_buffer = find_Two_Max_Buffer(ssd,STRIPENUM);

	for(chan=0;chan<ssd->parameter->channel_number;chan++)	     
	{
		i=(random_num+chan)%ssd->parameter->channel_number;
		flag=0;
		flag_gc=0;
		if((ssd->channel_head[i].current_state==CHANNEL_IDLE)||(ssd->channel_head[i].next_state==CHANNEL_IDLE&&ssd->channel_head[i].next_state_predict_time<=ssd->current_time))		
		{
			ssd->channel_head[i].current_state = CHANNEL_IDLE;
			if (ssd->gc_request>0)
			{
				if (ssd->channel_head[i].gc_command!=NULL)
				{
					flag_gc=gc(ssd,i,0);// Run garbage collection on this idle channel.
				}
				if (flag_gc==1)
				{
					continue;
				}
			}
            // Issue a command for a waiting read.
			services_2_r_wait(ssd,i,&flag,&chg_cur_time_flag);
		
			if((flag==0)&&(ssd->channel_head[i].subs_r_head!=NULL))                      /*if there are no new read request and data is ready in some dies, send these data to controller and response this request*/		
			{
                // Service reads waiting for data transfer.
				services_2_r_data_trans(ssd,i,&flag,&chg_cur_time_flag);
			}
			if(flag==0)   /*if there are no read request to take channel, we can serve write requests*/
			{	// Service pending writes.
				services_2_write(ssd,i,&flag,&chg_cur_time_flag);
			}	
			if(ssd->channel_head[i].current_state != CHANNEL_IDLE && ssd->channel_head[i].gc_req_nums != -1){
				int add = get_sub_num_channel(ssd, i) - ssd->channel_head[i].gc_req_nums + 1;
				ssd->allBlockReq += add;
				ssd->channel_head[i].gc_req_nums = -1;
			}
		}
	}

    if(ssd->ssd1_process_count >= 40){
        ssd->ssd1_process_speed = (ssd->ssd1_process_time_end)/ssd->ssd1_process_count;
        ssd->ssd1_process_count = 0;
        ssd->ssd1_process_time_end = 0;
    }
    if(ssd->ssd2_process_count >= 40){
        ssd->ssd2_process_speed = (ssd->ssd2_process_time_end)/ssd->ssd2_process_count;
        ssd->ssd2_process_count = 0;
        ssd->ssd2_process_time_end = 0;
    }
    if(ssd->ssd3_process_count >= 40){
        ssd->ssd3_process_speed = (ssd->ssd3_process_time_end)/ssd->ssd3_process_count;
        ssd->ssd3_process_count = 0;
        ssd->ssd3_process_time_end = 0;
    }
    if(ssd->ssd4_process_count >= 40){
        ssd->ssd4_process_speed = (ssd->ssd4_process_time_end)/ssd->ssd4_process_count;
        ssd->ssd4_process_count = 0;
        ssd->ssd4_process_time_end = 0;
    }

	return ssd;
}

/* Collect ready writes for a command on this channel and chip. */
struct ssd_info *dynamic_advanced_process(struct ssd_info *ssd,unsigned int channel,unsigned int chip)         
{
	unsigned int die=0,plane=0;
	unsigned int subs_count=0;
	int flag;
	unsigned int gate;                                                                    /*record the max subrequest that can be executed in the same channel. it will be used when channel-level priority order is highest and allocation scheme is full dynamic allocation*/
	unsigned int plane_place;                                                             /*record which plane has sub request in static allocation*/
	struct sub_request *sub=NULL,*p=NULL,*sub0=NULL,*sub1=NULL,*sub2=NULL,*sub3=NULL,*sub0_rw=NULL,*sub1_rw=NULL,*sub2_rw=NULL,*sub3_rw=NULL;
	struct sub_request ** subs=NULL;
	unsigned int max_sub_num=0;
	unsigned int die_token=0,plane_token=0;
	unsigned int * plane_bits=NULL;
	unsigned int interleaver_count=0;
	
	unsigned int mask=0x00000001;
	unsigned int i=0,j=0;
	
	max_sub_num=(ssd->parameter->die_chip)*(ssd->parameter->plane_die);
	gate=max_sub_num;
	subs=(struct sub_request **)malloc(max_sub_num*sizeof(struct sub_request *));
	alloc_assert(subs,"sub_request");
	
	for(i=0;i<max_sub_num;i++)
	{
		subs[i]=NULL;
	}
	
	if((ssd->parameter->allocation_scheme==0)&&(ssd->parameter->dynamic_allocation==0)&&(ssd->parameter->ad_priority2==0))
	{
		gate=ssd->real_time_subreq/ssd->parameter->channel_number;

		if(gate==0)
		{
			gate=1;
		}
		else
		{
			if(ssd->real_time_subreq%ssd->parameter->channel_number!=0)
			{
				gate++;
			}
		}
	}

	if ((ssd->parameter->allocation_scheme==0))                                           /* Collect candidates from the dynamic write queue. */
	{
		if(ssd->parameter->dynamic_allocation==0)
		{
			sub=ssd->subs_w_head;
		}
		else
		{
			sub=ssd->channel_head[channel].subs_w_head;
		}
		
		subs_count=0;
		
		while ((sub!=NULL)&&(subs_count<max_sub_num)&&(subs_count<gate))
		{
			if(sub->current_state==SR_WAIT)								
			{
				if ((sub->update==NULL)||((sub->update!=NULL)&&((sub->update->current_state==SR_COMPLETE)||((sub->update->next_state==SR_COMPLETE)&&(sub->update->next_state_predict_time<=ssd->current_time)))))    // A write is eligible once its update read has completed.
				{
					subs[subs_count]=sub;
					subs_count++;
				}						
			}
			
			p=sub;
			sub=sub->next_node;	
		}

		if (subs_count==0)                                                               /* No eligible subrequests were found. */
		{
			for(i=0;i<max_sub_num;i++)
			{
				subs[i]=NULL;
			}
			free(subs);

			subs=NULL;
			free(plane_bits);
			return NULL;
		}
		if(subs_count>=2)
		{
		    /* Combine interleaving and two-plane programming when both commands are enabled. */
			if (((ssd->parameter->advanced_commands&AD_TWOPLANE)==AD_TWOPLANE)&&((ssd->parameter->advanced_commands&AD_INTERLEAVE)==AD_INTERLEAVE))     
			{                                                                        
				get_ppn_for_advanced_commands(ssd,channel,chip,subs,subs_count,INTERLEAVE_TWO_PLANE); 
			}
			else if (((ssd->parameter->advanced_commands&AD_TWOPLANE)==AD_TWOPLANE)&&((ssd->parameter->advanced_commands&AD_INTERLEAVE)!=AD_INTERLEAVE))
			{
				if(subs_count>ssd->parameter->plane_die)
				{	
					for(i=ssd->parameter->plane_die;i<subs_count;i++)
					{
						subs[i]=NULL;
					}
					subs_count=ssd->parameter->plane_die;
				}
				get_ppn_for_advanced_commands(ssd,channel,chip,subs,subs_count,TWO_PLANE);
			}
			else if (((ssd->parameter->advanced_commands&AD_TWOPLANE)!=AD_TWOPLANE)&&((ssd->parameter->advanced_commands&AD_INTERLEAVE)==AD_INTERLEAVE))
			{
				
				if(subs_count>ssd->parameter->die_chip)
				{	
					for(i=ssd->parameter->die_chip;i<subs_count;i++)
					{
						subs[i]=NULL;
					}
					subs_count=ssd->parameter->die_chip;
				}
				get_ppn_for_advanced_commands(ssd,channel,chip,subs,subs_count,INTERLEAVE);
			}
			else
			{
				for(i=1;i<subs_count;i++)
				{
					subs[i]=NULL;
				}
				subs_count=1;
				get_ppn_for_normal_command(ssd,channel,chip,subs[0]);
			}
			
		}//if(subs_count>=2)
		else if(subs_count==1)     //only one request
		{
			get_ppn_for_normal_command(ssd,channel,chip,subs[0]);
		}
		
	}//if ((ssd->parameter->allocation_scheme==0)) 
	else                                                                                  /* Use the channel queue for statically placed writes. */
	{
		    /* Group the channel's queued writes by their assigned die and plane. */
			sub=ssd->channel_head[channel].subs_w_head;
			plane_bits=(unsigned int * )malloc((ssd->parameter->die_chip)*sizeof(unsigned int));
			alloc_assert(plane_bits,"plane_bits");
			memset(plane_bits,0, (ssd->parameter->die_chip)*sizeof(unsigned int));

			for(i=0;i<ssd->parameter->die_chip;i++)
			{
				plane_bits[i]=0x00000000;
			}
			subs_count=0;
			
			while ((sub!=NULL)&&(subs_count<max_sub_num))
			{
				if(sub->current_state==SR_WAIT)								
				{
					if ((sub->update==NULL)||((sub->update!=NULL)&&((sub->update->current_state==SR_COMPLETE)||((sub->update->next_state==SR_COMPLETE)&&(sub->update->next_state_predict_time<=ssd->current_time)))))
					{
						if (sub->location->chip==chip)
						{
							plane_place=0x00000001<<(sub->location->plane);
	
							if ((plane_bits[sub->location->die]&plane_place)!=plane_place)      //we have not add sub request to this plane
							{
								subs[sub->location->die*ssd->parameter->plane_die+sub->location->plane]=sub;
								subs_count++;
								plane_bits[sub->location->die]=(plane_bits[sub->location->die]|plane_place);
							}
						}
					}						
				}
				sub=sub->next_node;	
			}//while ((sub!=NULL)&&(subs_count<max_sub_num))

			if (subs_count==0)                                                            /* No eligible subrequests were found. */
			{
				for(i=0;i<max_sub_num;i++)
				{
					subs[i]=NULL;
				}
				free(subs);
				subs=NULL;
				free(plane_bits);
				return NULL;
			}
			
			flag=0;
			if (ssd->parameter->advanced_commands!=0)
			{
				if ((ssd->parameter->advanced_commands&AD_COPYBACK)==AD_COPYBACK)        /* Check whether copyback is available. */
				{
					if (subs_count>1)                                                    /* Multiple writes are available for the command. */
					{
						get_ppn_for_advanced_commands(ssd,channel,chip,subs,subs_count,COPY_BACK);
					} 
					else
					{
						for(i=0;i<max_sub_num;i++)
						{
							if(subs[i]!=NULL)
							{
								break;
							}
						}
						get_ppn_for_normal_command(ssd,channel,chip,subs[i]);
					}
				
				}// if ((ssd->parameter->advanced_commands&AD_COPYBACK)==AD_COPYBACK)
				else                                                                     /* Handle a single write with copyback enabled. */
				{
					if (subs_count>1)                                                    /* Multiple writes are available for the command. */
					{
						if (((ssd->parameter->advanced_commands&AD_INTERLEAVE)==AD_INTERLEAVE)&&((ssd->parameter->advanced_commands&AD_TWOPLANE)==AD_TWOPLANE))
						{
							get_ppn_for_advanced_commands(ssd,channel,chip,subs,subs_count,INTERLEAVE_TWO_PLANE);
						} 
						else if (((ssd->parameter->advanced_commands&AD_INTERLEAVE)==AD_INTERLEAVE)&&((ssd->parameter->advanced_commands&AD_TWOPLANE)!=AD_TWOPLANE))
						{
							for(die=0;die<ssd->parameter->die_chip;die++)
							{
								if(plane_bits[die]!=0x00000000)
								{
									for(i=0;i<ssd->parameter->plane_die;i++)
									{
										plane_token=ssd->channel_head[channel].chip_head[chip].die_head[die].token;
										ssd->channel_head[channel].chip_head[chip].die_head[die].token=(plane_token+1)%ssd->parameter->plane_die;
										mask=0x00000001<<plane_token;
										if((plane_bits[die]&mask)==mask)
										{
											plane_bits[die]=mask;
											break;
										}
									}
									for(i=i+1;i<ssd->parameter->plane_die;i++)
									{
										plane=(plane_token+1)%ssd->parameter->plane_die;
										subs[die*ssd->parameter->plane_die+plane]=NULL;
										subs_count--;
									}
									interleaver_count++;
								}//if(plane_bits[die]!=0x00000000)
							}//for(die=0;die<ssd->parameter->die_chip;die++)
							if(interleaver_count>=2)
							{
								get_ppn_for_advanced_commands(ssd,channel,chip,subs,subs_count,INTERLEAVE);
							}
							else
							{
								for(i=0;i<max_sub_num;i++)
								{
									if(subs[i]!=NULL)
									{
										break;
									}
								}
								get_ppn_for_normal_command(ssd,channel,chip,subs[i]);	
							}
						}//else if (((ssd->parameter->advanced_commands&AD_INTERLEAVE)==AD_INTERLEAVE)&&((ssd->parameter->advanced_commands&AD_TWOPLANE)!=AD_TWOPLANE))
						else if (((ssd->parameter->advanced_commands&AD_INTERLEAVE)!=AD_INTERLEAVE)&&((ssd->parameter->advanced_commands&AD_TWOPLANE)==AD_TWOPLANE))
						{
							for(i=0;i<ssd->parameter->die_chip;i++)
							{
								die_token=ssd->channel_head[channel].chip_head[chip].token;
								ssd->channel_head[channel].chip_head[chip].token=(die_token+1)%ssd->parameter->die_chip;
								if(size(plane_bits[die_token])>1)
								{
									break;
								}
								
							}
							
							if(i<ssd->parameter->die_chip)
							{
								for(die=0;die<ssd->parameter->die_chip;die++)
								{
									if(die!=die_token)
									{
										for(plane=0;plane<ssd->parameter->plane_die;plane++)
										{
											if(subs[die*ssd->parameter->plane_die+plane]!=NULL)
											{
												subs[die*ssd->parameter->plane_die+plane]=NULL;
												subs_count--;
											}
										}
									}
								}
								get_ppn_for_advanced_commands(ssd,channel,chip,subs,subs_count,TWO_PLANE);
							}//if(i<ssd->parameter->die_chip)
							else
							{
								for(i=0;i<ssd->parameter->die_chip;i++)
								{
									die_token=ssd->channel_head[channel].chip_head[chip].token;
									ssd->channel_head[channel].chip_head[chip].token=(die_token+1)%ssd->parameter->die_chip;
									if(plane_bits[die_token]!=0x00000000)
									{
										for(j=0;j<ssd->parameter->plane_die;j++)
										{
											plane_token=ssd->channel_head[channel].chip_head[chip].die_head[die_token].token;
											ssd->channel_head[channel].chip_head[chip].die_head[die_token].token=(plane_token+1)%ssd->parameter->plane_die;
											if(((plane_bits[die_token])&(0x00000001<<plane_token))!=0x00000000)
											{
												sub=subs[die_token*ssd->parameter->plane_die+plane_token];
												break;
											}
										}
									}
								}//for(i=0;i<ssd->parameter->die_chip;i++)
								get_ppn_for_normal_command(ssd,channel,chip,sub);
							}//else
						}//else if (((ssd->parameter->advanced_commands&AD_INTERLEAVE)!=AD_INTERLEAVE)&&((ssd->parameter->advanced_commands&AD_TWOPLANE)==AD_TWOPLANE))
					}//if (subs_count>1)  
					else
					{
						for(i=0;i<ssd->parameter->die_chip;i++)
						{
							die_token=ssd->channel_head[channel].chip_head[chip].token;
							ssd->channel_head[channel].chip_head[chip].token=(die_token+1)%ssd->parameter->die_chip;
							if(plane_bits[die_token]!=0x00000000)
							{
								for(j=0;j<ssd->parameter->plane_die;j++)
								{
									plane_token=ssd->channel_head[channel].chip_head[chip].die_head[die_token].token;
									ssd->channel_head[channel].chip_head[chip].die_head[die_token].token=(plane_token+1)%ssd->parameter->plane_die;
									if(((plane_bits[die_token])&(0x00000001<<plane_token))!=0x00000000)
									{
										sub=subs[die_token*ssd->parameter->plane_die+plane_token];
										break;
									}
								}
								if(sub!=NULL)
								{
									break;
								}
							}
						}//for(i=0;i<ssd->parameter->die_chip;i++)
						get_ppn_for_normal_command(ssd,channel,chip,sub);
					}//else
				}
			}//if (ssd->parameter->advanced_commands!=0)
			else
			{
				for(i=0;i<ssd->parameter->die_chip;i++)
				{
					die_token=ssd->channel_head[channel].chip_head[chip].token;
					ssd->channel_head[channel].chip_head[chip].token=(die_token+1)%ssd->parameter->die_chip;
					if(plane_bits[die_token]!=0x00000000)
					{
						for(j=0;j<ssd->parameter->plane_die;j++)
						{
							plane_token=ssd->channel_head[channel].chip_head[chip].die_head[die_token].token;
							ssd->channel_head[channel].chip_head[chip].die_head[die].token=(plane_token+1)%ssd->parameter->plane_die;
							if(((plane_bits[die_token])&(0x00000001<<plane_token))!=0x00000000)
							{
								sub=subs[die_token*ssd->parameter->plane_die+plane_token];
								break;
							}
						}
						if(sub!=NULL)
						{
							break;
						}
					}
				}//for(i=0;i<ssd->parameter->die_chip;i++)
				get_ppn_for_normal_command(ssd,channel,chip,sub);
			}//else
		
	}//else

	for(i=0;i<max_sub_num;i++)
	{
		subs[i]=NULL;
	}
	free(subs);
	subs=NULL;
	free(plane_bits);
	return ssd;
}

/* Allocate a physical page for an ordinary write. */
Status get_ppn_for_normal_command(struct ssd_info * ssd, unsigned int channel,unsigned int chip, struct sub_request * sub)
{
	unsigned int die=0;
	unsigned int plane=0;
	if(sub==NULL)
	{
		return ERROR;
	}
	
	if (ssd->parameter->allocation_scheme==DYNAMIC_ALLOCATION)
	{
		die=ssd->channel_head[channel].chip_head[chip].token;
		plane=ssd->channel_head[channel].chip_head[chip].die_head[die].token;
		get_ppn(ssd,channel,chip,die,plane,sub);
		ssd->channel_head[channel].chip_head[chip].die_head[die].token=(plane+1)%ssd->parameter->plane_die;
		ssd->channel_head[channel].chip_head[chip].token=(die+1)%ssd->parameter->die_chip;
		
		compute_serve_time(ssd,channel,chip,die,&sub,1,NORMAL);
		return SUCCESS;
	}
	else
	{
		die=sub->location->die;
		plane=sub->location->plane;
		get_ppn(ssd,channel,chip,die,plane,sub);   
		compute_serve_time(ssd,channel,chip,die,&sub,1,NORMAL);
		return SUCCESS;
	}

}



/* Allocate pages for an advanced command. Multi-plane writes require aligned pages in
 * different planes. Update placement tokens and check whether to trigger GC. */
Status get_ppn_for_advanced_commands(struct ssd_info *ssd,unsigned int channel,unsigned int chip,struct sub_request * * subs ,unsigned int subs_count,unsigned int command)      
{
	unsigned int die=0,plane=0;
	unsigned int die_token=0,plane_token=0;
	struct sub_request * sub=NULL;
	unsigned int i=0,j=0,k=0;
	unsigned int unvalid_subs_count=0;
	unsigned int valid_subs_count=0;
	unsigned int interleave_flag=FALSE;
	unsigned int multi_plane_falg=FALSE;
	unsigned int max_subs_num=0;
	struct sub_request * first_sub_in_chip=NULL;
	struct sub_request * first_sub_in_die=NULL;
	struct sub_request * second_sub_in_die=NULL;
	unsigned int state=SUCCESS;
	unsigned int multi_plane_flag=FALSE;

	max_subs_num=ssd->parameter->die_chip*ssd->parameter->plane_die;
	
	if (ssd->parameter->allocation_scheme==DYNAMIC_ALLOCATION)                         /* Allocate destinations dynamically. */
	{
		if((command==INTERLEAVE_TWO_PLANE)||(command==COPY_BACK))                      /* Assign pages for the combined interleave/two-plane or copyback command. */
		{
			for(i=0;i<subs_count;i++)
			{
				die=ssd->channel_head[channel].chip_head[chip].token;
				if(i<ssd->parameter->die_chip)                                         /* Assign an initial subrequest to each available die. */
				{
					plane=ssd->channel_head[channel].chip_head[chip].die_head[die].token;
					get_ppn(ssd,channel,chip,die,plane,subs[i]);
					ssd->channel_head[channel].chip_head[chip].die_head[die].token=(plane+1)%ssd->parameter->plane_die;
				}
				else                                                                  
				{   
					/* Align additional writes with the page already selected on their die. Use the
					 * combined command when alignment succeeds. */
					state=make_level_page(ssd,subs[i%ssd->parameter->die_chip],subs[i]);
					if(state!=SUCCESS)                                                 
					{
						subs[i]=NULL;
						unvalid_subs_count++;
					}
					else
					{
						multi_plane_flag=TRUE;
					}
				}
				ssd->channel_head[channel].chip_head[chip].token=(die+1)%ssd->parameter->die_chip;
			}
			valid_subs_count=subs_count-unvalid_subs_count;
			ssd->interleave_count++;
			if(multi_plane_flag==TRUE)
			{
				ssd->inter_mplane_count++;
				compute_serve_time(ssd,channel,chip,0,subs,valid_subs_count,INTERLEAVE_TWO_PLANE);/* Account for the combined command's service time. */
			}
			else
			{
				compute_serve_time(ssd,channel,chip,0,subs,valid_subs_count,INTERLEAVE);
			}
			return SUCCESS;
		}//if((command==INTERLEAVE_TWO_PLANE)||(command==COPY_BACK))
		else if(command==INTERLEAVE)
		{
			/* Interleave writes across dies. Within a die, two-plane commands need matching page
			 * offsets. */
			for(i=0;(i<subs_count)&&(i<ssd->parameter->die_chip);i++)
			{
				die=ssd->channel_head[channel].chip_head[chip].token;
				plane=ssd->channel_head[channel].chip_head[chip].die_head[die].token;
				get_ppn(ssd,channel,chip,die,plane,subs[i]);
				ssd->channel_head[channel].chip_head[chip].die_head[die].token=(plane+1)%ssd->parameter->plane_die;
				ssd->channel_head[channel].chip_head[chip].token=(die+1)%ssd->parameter->die_chip;
				valid_subs_count++;
			}
			ssd->interleave_count++;
			compute_serve_time(ssd,channel,chip,0,subs,valid_subs_count,INTERLEAVE);
			return SUCCESS;
		}//else if(command==INTERLEAVE)
		else if(command==TWO_PLANE)
		{
			if(subs_count<2)
			{
				return ERROR;
			}
			die=ssd->channel_head[channel].chip_head[chip].token;
			for(j=0;j<subs_count;j++)
			{
				if(j==1)
				{
					state=find_level_page(ssd,channel,chip,die,subs[0],subs[1]);        /* Find aligned pages for the first pair of two-plane writes. */
					if(state!=SUCCESS)
					{
						get_ppn_for_normal_command(ssd,channel,chip,subs[0]);           /* Fall back to a normal write when the pair cannot be aligned. */
						return FAILURE;
					}
					else
					{
						valid_subs_count=2;
					}
				}
				else if(j>1)
				{
					state=make_level_page(ssd,subs[0],subs[j]);                         /* Align this subrequest with the first page in the two-plane group. */
					if(state!=SUCCESS)
					{
						for(k=j;k<subs_count;k++)
						{
							subs[k]=NULL;
						}
						subs_count=j;
						break;
					}
					else
					{
						valid_subs_count++;
					}
				}
			}//for(j=0;j<subs_count;j++)
			ssd->channel_head[channel].chip_head[chip].token=(die+1)%ssd->parameter->die_chip;
			ssd->m_plane_prog_count++;
			compute_serve_time(ssd,channel,chip,die,subs,valid_subs_count,TWO_PLANE);
			return SUCCESS;
		}//else if(command==TWO_PLANE)
		else 
		{
			return ERROR;
		}
	}//if (ssd->parameter->allocation_scheme==DYNAMIC_ALLOCATION)
	else                                                                              /* Use the statically assigned locations. */
	{
		if((command==INTERLEAVE_TWO_PLANE)||(command==COPY_BACK))
		{
			for(die=0;die<ssd->parameter->die_chip;die++)
			{
				first_sub_in_die=NULL;
				for(plane=0;plane<ssd->parameter->plane_die;plane++)
				{
					sub=subs[die*ssd->parameter->plane_die+plane];
					if(sub!=NULL)
					{
						if(first_sub_in_die==NULL)
						{
							first_sub_in_die=sub;
							get_ppn(ssd,channel,chip,die,plane,sub);
						}
						else
						{
							state=make_level_page(ssd,first_sub_in_die,sub);
							if(state!=SUCCESS)
							{
								subs[die*ssd->parameter->plane_die+plane]=NULL;
								subs_count--;
								sub=NULL;
							}
							else
							{
								multi_plane_flag=TRUE;
							}
						}
					}
				}
			}
			if(multi_plane_flag==TRUE)
			{
				ssd->inter_mplane_count++;
				compute_serve_time(ssd,channel,chip,0,subs,valid_subs_count,INTERLEAVE_TWO_PLANE);
				return SUCCESS;
			}
			else
			{
				compute_serve_time(ssd,channel,chip,0,subs,valid_subs_count,INTERLEAVE);
				return SUCCESS;
			}
		}//if((command==INTERLEAVE_TWO_PLANE)||(command==COPY_BACK))
		else if(command==INTERLEAVE)
		{
			for(die=0;die<ssd->parameter->die_chip;die++)
			{	
				first_sub_in_die=NULL;
				for(plane=0;plane<ssd->parameter->plane_die;plane++)
				{
					sub=subs[die*ssd->parameter->plane_die+plane];
					if(sub!=NULL)
					{
						if(first_sub_in_die==NULL)
						{
							first_sub_in_die=sub;
							get_ppn(ssd,channel,chip,die,plane,sub);
							valid_subs_count++;
						}
						else
						{
							subs[die*ssd->parameter->plane_die+plane]=NULL;
							subs_count--;
							sub=NULL;
						}
					}
				}
			}
			if(valid_subs_count>1)
			{
				ssd->interleave_count++;
			}
			compute_serve_time(ssd,channel,chip,0,subs,valid_subs_count,INTERLEAVE);	
		}//else if(command==INTERLEAVE)
		else if(command==TWO_PLANE)
		{
			for(die=0;die<ssd->parameter->die_chip;die++)
			{	
				first_sub_in_die=NULL;
				second_sub_in_die=NULL;
				for(plane=0;plane<ssd->parameter->plane_die;plane++)
				{
					sub=subs[die*ssd->parameter->plane_die+plane];
					if(sub!=NULL)
					{	
						if(first_sub_in_die==NULL)
						{
							first_sub_in_die=sub;
						}
						else if(second_sub_in_die==NULL)
						{
							second_sub_in_die=sub;
							state=find_level_page(ssd,channel,chip,die,first_sub_in_die,second_sub_in_die);
							if(state!=SUCCESS)
							{
								subs[die*ssd->parameter->plane_die+plane]=NULL;
								subs_count--;
								second_sub_in_die=NULL;
								sub=NULL;
							}
							else
							{
								valid_subs_count=2;
							}
						}
						else
						{
							state=make_level_page(ssd,first_sub_in_die,sub);
							if(state!=SUCCESS)
							{
								subs[die*ssd->parameter->plane_die+plane]=NULL;
								subs_count--;
								sub=NULL;
							}
							else
							{
								valid_subs_count++;
							}
						}
					}//if(sub!=NULL)
				}//for(plane=0;plane<ssd->parameter->plane_die;plane++)
				if(second_sub_in_die!=NULL)
				{
					multi_plane_flag=TRUE;
					break;
				}
			}//for(die=0;die<ssd->parameter->die_chip;die++)
			if(multi_plane_flag==TRUE)
			{
				ssd->m_plane_prog_count++;
				compute_serve_time(ssd,channel,chip,die,subs,valid_subs_count,TWO_PLANE);
				return SUCCESS;
			}//if(multi_plane_flag==TRUE)
			else
			{
				i=0;
				sub=NULL;
				while((sub==NULL)&&(i<max_subs_num))
				{
					sub=subs[i];
					i++;
				}
				if(sub!=NULL)
				{
					get_ppn_for_normal_command(ssd,channel,chip,sub);
					return FAILURE;
				}
				else 
				{
					return ERROR;
				}
			}//else
		}//else if(command==TWO_PLANE)
		else
		{
			return ERROR;
		}
	}// End of static placement.
}


/* Place sub1 at the same block and page offset as sub0 on another plane. */
Status make_level_page(struct ssd_info * ssd, struct sub_request * sub0,struct sub_request * sub1)
{
	unsigned int i=0,j=0,k=0;
	unsigned int channel=0,chip=0,die=0,plane0=0,plane1=0,block0=0,block1=0,page0=0,page1=0;
	unsigned int active_block0=0,active_block1=0;
	unsigned int old_plane_token=0;
	
	if((sub0==NULL)||(sub1==NULL)||(sub0->location==NULL))
	{
		return ERROR;
	}
	channel=sub0->location->channel;
	chip=sub0->location->chip;
	die=sub0->location->die;
	plane0=sub0->location->plane;
	block0=sub0->location->block;
	page0=sub0->location->page;
	old_plane_token=ssd->channel_head[channel].chip_head[chip].die_head[die].token;

	/* Use the die's token to select another plane, keeping sub0's channel, chip, die,
	 * block and page. */
	if(ssd->parameter->allocation_scheme==DYNAMIC_ALLOCATION)                             
	{
		old_plane_token=ssd->channel_head[channel].chip_head[chip].die_head[die].token;
		for(i=0;i<ssd->parameter->plane_die;i++)
		{
			plane1=ssd->channel_head[channel].chip_head[chip].die_head[die].token;
			if(ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane1].add_reg_ppn==-1)
			{
				find_active_block(ssd,channel,chip,die,plane1);                               /* Find the active block in the candidate plane. */
				block1=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane1].active_block;

				/* If the active block matches, check the next writable page and whether it can be
				 * advanced to the target. */
				if(block1==block0)
				{
					page1=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane1].blk_head[block1].last_write_page+1;
					if(page1==page0)
					{
						break;
					}
					else if(page1<page0)
					{
						if (ssd->parameter->greed_MPW_ad==1)                                  /* Greedy multi-plane programming may skip pages to achieve alignment. */
						{                                                                   
							// make_same_level(ssd,channel,chip,die,plane1,active_block1,page0); /* Advance to the target page. */
							make_same_level(ssd,channel,chip,die,plane1,block1,page0);
							break;
						}    
					}
				}//if(block1==block0)
			}
			ssd->channel_head[channel].chip_head[chip].die_head[die].token=(plane1+1)%ssd->parameter->plane_die;
		}//for(i=0;i<ssd->parameter->plane_die;i++)
		if(i<ssd->parameter->plane_die)
		{
			flash_page_state_modify(ssd,sub1,channel,chip,die,plane1,block1,page0);          /* Record the aligned physical location and update the page mapping. */
			//flash_page_state_modify(ssd,sub1,channel,chip,die,plane1,block1,page1);
			ssd->channel_head[channel].chip_head[chip].die_head[die].token=(plane1+1)%ssd->parameter->plane_die;
			return SUCCESS;
		}
		else
		{
			ssd->channel_head[channel].chip_head[chip].die_head[die].token=old_plane_token;
			return FAILURE;
		}
	}
	else                                                                                      /* Use the statically assigned locations. */
	{
		if((sub1->location==NULL)||(sub1->location->channel!=channel)||(sub1->location->chip!=chip)||(sub1->location->die!=die))
		{
			return ERROR;
		}
		plane1=sub1->location->plane;
		if(ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane1].add_reg_ppn==-1)
		{
			find_active_block(ssd,channel,chip,die,plane1);
			block1=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane1].active_block;
			if(block1==block0)
			{
				page1=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane1].blk_head[block1].last_write_page+1;
				if(page1>page0)
				{
					return FAILURE;
				}
				else if(page1<page0)
				{
					if (ssd->parameter->greed_MPW_ad==1)
					{ 
						// make_same_level(ssd,channel,chip,die,plane1,active_block1,page0); /* Align this plane with page0. */
                        make_same_level(ssd,channel,chip,die,plane1,block1,page0);
						flash_page_state_modify(ssd,sub1,channel,chip,die,plane1,block1,page0);
						//flash_page_state_modify(ssd,sub1,channel,chip,die,plane1,block1,page1);
						return SUCCESS;
					}
					else
					{
						return FAILURE;
					}					
				}
				else
				{
					flash_page_state_modify(ssd,sub1,channel,chip,die,plane1,block1,page0);
					//flash_page_state_modify(ssd,sub1,channel,chip,die,plane1,block1,page1);
					return SUCCESS;
				}
				
			}
			else
			{
				return FAILURE;
			}
			
		}
		else
		{
			return ERROR;
		}
	}
	
}

/* Find writable locations for both subrequests with matching block and page offsets on
 * different planes of one die. */
Status find_level_page(struct ssd_info *ssd,unsigned int channel,unsigned int chip,unsigned int die,struct sub_request *subA,struct sub_request *subB)       
{
	unsigned int i,planeA,planeB,active_blockA,active_blockB,pageA,pageB,aim_page,old_plane;
	struct gc_operation *gc_node;

	old_plane=ssd->channel_head[channel].chip_head[chip].die_head[die].token;
    
	/* Select a pair of planes using the die's placement token. */
	if (ssd->parameter->allocation_scheme==0)                                                
	{
		planeA=ssd->channel_head[channel].chip_head[chip].die_head[die].token;
		if (planeA%2==0)
		{
			planeB=planeA+1;
			ssd->channel_head[channel].chip_head[chip].die_head[die].token=(ssd->channel_head[channel].chip_head[chip].die_head[die].token+2)%ssd->parameter->plane_die;
		} 
		else
		{
			planeA=(planeA+1)%ssd->parameter->plane_die;
			planeB=planeA+1;
			ssd->channel_head[channel].chip_head[chip].die_head[die].token=(ssd->channel_head[channel].chip_head[chip].die_head[die].token+3)%ssd->parameter->plane_die;
		}
	} 
	else                                                                                     /* Use the planes already assigned to the subrequests. */
	{
		planeA=subA->location->plane;
		planeB=subB->location->plane;
	}
	find_active_block(ssd,channel,chip,die,planeA);                                          /* Find the active block in each plane. */
	find_active_block(ssd,channel,chip,die,planeB);
	active_blockA=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].active_block;
	active_blockB=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].active_block;

	
    
	/* Compare the next writable pages when both planes have the same active block. */
	if (active_blockA==active_blockB)
	{
		pageA=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].blk_head[active_blockA].last_write_page+1;      
		pageB=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].blk_head[active_blockB].last_write_page+1;
		if (pageA==pageB)                                                                    /* Both pages are already at the same offset. */
		{
			flash_page_state_modify(ssd,subA,channel,chip,die,planeA,active_blockA,pageA);
			flash_page_state_modify(ssd,subB,channel,chip,die,planeB,active_blockB,pageB);
		} 
		else
		{
			if (ssd->parameter->greed_MPW_ad==1)                                             /* Greedy mode can advance the plane that is behind. */
			{
				if (pageA<pageB)                                                            
				{
					aim_page=pageB;
					make_same_level(ssd,channel,chip,die,planeA,active_blockA,aim_page);     /* Advance the candidate plane to the common page offset. */
				}
				else
				{
					aim_page=pageA;
					make_same_level(ssd,channel,chip,die,planeB,active_blockB,aim_page);    
				}
				flash_page_state_modify(ssd,subA,channel,chip,die,planeA,active_blockA,aim_page);
				flash_page_state_modify(ssd,subB,channel,chip,die,planeB,active_blockB,aim_page);
			} 
			else                                                                             /* Greedy multi-plane programming may skip pages to achieve alignment. */
			{
				subA=NULL;
				subB=NULL;
				ssd->channel_head[channel].chip_head[chip].die_head[die].token=old_plane;
				return FAILURE;
			}
		}
	}
	/* The planes have different active blocks. Look for a common writable block. */
	else
	{   
		pageA=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].blk_head[active_blockA].last_write_page+1;      
		pageB=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].blk_head[active_blockB].last_write_page+1;
		if (pageA<pageB)
		{
			if (ssd->parameter->greed_MPW_ad==1)                                             /* Greedy mode can advance the plane that is behind. */
			{
				/* Check whether the other plane can write the matching page in this block. */
				if (ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].blk_head[active_blockB].page_head[pageB].free_state==PG_SUB)    
				{
					make_same_level(ssd,channel,chip,die,planeA,active_blockB,pageB);
					flash_page_state_modify(ssd,subA,channel,chip,die,planeA,active_blockB,pageB);
					flash_page_state_modify(ssd,subB,channel,chip,die,planeB,active_blockB,pageB);
				}
                /* Search other blocks for a pair of aligned writable pages. */
				else    
				{
					for (i=0;i<ssd->parameter->block_plane;i++)
					{
						pageA=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].blk_head[i].last_write_page+1;
						pageB=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].blk_head[i].last_write_page+1;
						if ((pageA<ssd->parameter->page_block)&&(pageB<ssd->parameter->page_block))
						{
							if (pageA<pageB)
							{
								if (ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].blk_head[i].page_head[pageB].free_state==PG_SUB)
								{
									aim_page=pageB;
									make_same_level(ssd,channel,chip,die,planeA,i,aim_page);
									break;
								}
							} 
							else
							{
								if (ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].blk_head[i].page_head[pageA].free_state==PG_SUB)
								{
									aim_page=pageA;
									make_same_level(ssd,channel,chip,die,planeB,i,aim_page);
									break;
								}
							}
						}
					}//for (i=0;i<ssd->parameter->block_plane;i++)
					if (i<ssd->parameter->block_plane)
					{
						flash_page_state_modify(ssd,subA,channel,chip,die,planeA,i,aim_page);
						flash_page_state_modify(ssd,subB,channel,chip,die,planeB,i,aim_page);
					} 
					else
					{
						subA=NULL;
						subB=NULL;
						ssd->channel_head[channel].chip_head[chip].die_head[die].token=old_plane;
						return FAILURE;
					}
				}
			}//if (ssd->parameter->greed_MPW_ad==1)  
			else
			{
				subA=NULL;
				subB=NULL;
				ssd->channel_head[channel].chip_head[chip].die_head[die].token=old_plane;
				return FAILURE;
			}
		}//if (pageA<pageB)
		else
		{
			if (ssd->parameter->greed_MPW_ad==1)     
			{
				if (ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].blk_head[active_blockA].page_head[pageA].free_state==PG_SUB)
				{
					make_same_level(ssd,channel,chip,die,planeB,active_blockA,pageA);
					flash_page_state_modify(ssd,subA,channel,chip,die,planeA,active_blockA,pageA);
					flash_page_state_modify(ssd,subB,channel,chip,die,planeB,active_blockA,pageA);
				}
				else    
				{
					for (i=0;i<ssd->parameter->block_plane;i++)
					{
						pageA=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].blk_head[i].last_write_page+1;
						pageB=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].blk_head[i].last_write_page+1;
						if ((pageA<ssd->parameter->page_block)&&(pageB<ssd->parameter->page_block))
						{
							if (pageA<pageB)
							{
								if (ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].blk_head[i].page_head[pageB].free_state==PG_SUB)
								{
									aim_page=pageB;
									make_same_level(ssd,channel,chip,die,planeA,i,aim_page);
									break;
								}
							} 
							else
							{
								if (ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].blk_head[i].page_head[pageA].free_state==PG_SUB)
								{
									aim_page=pageA;
									make_same_level(ssd,channel,chip,die,planeB,i,aim_page);
									break;
								}
							}
						}
					}//for (i=0;i<ssd->parameter->block_plane;i++)
					if (i<ssd->parameter->block_plane)
					{
						flash_page_state_modify(ssd,subA,channel,chip,die,planeA,i,aim_page);
						flash_page_state_modify(ssd,subB,channel,chip,die,planeB,i,aim_page);
					} 
					else
					{
						subA=NULL;
						subB=NULL;
						ssd->channel_head[channel].chip_head[chip].die_head[die].token=old_plane;
						return FAILURE;
					}
				}
			} //if (ssd->parameter->greed_MPW_ad==1) 
			else
			{
				if ((pageA==pageB)&&(pageA==0))
				{
					/* Try the block and offset from either plane as the shared destination. */
					if ((ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].blk_head[active_blockA].page_head[pageA].free_state==PG_SUB)
					  &&(ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].blk_head[active_blockA].page_head[pageA].free_state==PG_SUB))
					{
						flash_page_state_modify(ssd,subA,channel,chip,die,planeA,active_blockA,pageA);
						flash_page_state_modify(ssd,subB,channel,chip,die,planeB,active_blockA,pageA);
					}
					else if ((ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].blk_head[active_blockB].page_head[pageA].free_state==PG_SUB)
						   &&(ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].blk_head[active_blockB].page_head[pageA].free_state==PG_SUB))
					{
						flash_page_state_modify(ssd,subA,channel,chip,die,planeA,active_blockB,pageA);
						flash_page_state_modify(ssd,subB,channel,chip,die,planeB,active_blockB,pageA);
					}
					else
					{
						subA=NULL;
						subB=NULL;
						ssd->channel_head[channel].chip_head[chip].die_head[die].token=old_plane;
						return FAILURE;
					}
				}
				else
				{
					subA=NULL;
					subB=NULL;
					ssd->channel_head[channel].chip_head[chip].die_head[die].token=old_plane;
					return ERROR;
				}
			}
		}
	}

	if (ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeA].free_page<(ssd->parameter->page_block*ssd->parameter->block_plane*ssd->parameter->gc_hard_threshold))
	{
		gc_node=(struct gc_operation *)malloc(sizeof(struct gc_operation));
		alloc_assert(gc_node,"gc_node");
		memset(gc_node,0, sizeof(struct gc_operation));

		gc_node->next_node=NULL;
		gc_node->chip=chip;
		gc_node->die=die;
		gc_node->plane=planeA;
		gc_node->block=0xffffffff;
		gc_node->page=0;
		gc_node->state=GC_WAIT;
		gc_node->priority=GC_UNINTERRUPT;
		gc_node->next_node=ssd->channel_head[channel].gc_command;
		ssd->channel_head[channel].gc_command=gc_node;
		ssd->gc_request++;
	}
	if (ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[planeB].free_page<(ssd->parameter->page_block*ssd->parameter->block_plane*ssd->parameter->gc_hard_threshold))
	{
		gc_node=(struct gc_operation *)malloc(sizeof(struct gc_operation));
		alloc_assert(gc_node,"gc_node");
		memset(gc_node,0, sizeof(struct gc_operation));

		gc_node->next_node=NULL;
		gc_node->chip=chip;
		gc_node->die=die;
		gc_node->plane=planeB;
		gc_node->block=0xffffffff;
		gc_node->page=0;
		gc_node->state=GC_WAIT;
		gc_node->priority=GC_UNINTERRUPT;
		gc_node->next_node=ssd->channel_head[channel].gc_command;
		ssd->channel_head[channel].gc_command=gc_node;
		ssd->gc_request++;
	}

	return SUCCESS;     
}

/* Record the programmed page and update the DRAM mapping for this LPN. */
struct ssd_info *flash_page_state_modify(struct ssd_info *ssd,struct sub_request *sub,unsigned int channel,unsigned int chip,unsigned int die,unsigned int plane,unsigned int block,unsigned int page)
{
	unsigned int ppn,full_page;
	struct local *location;
	struct direct_erase *new_direct_erase,*direct_erase_node;
	
	full_page=~(0xffffffff<<ssd->parameter->subpage_page);
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].last_write_page=page;
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].free_page_num--;
	if(page%2==0){
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].free_lsb_num--;
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].free_lsb_num--;
		ssd->free_lsb_count--;
		}
	else{
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].free_msb_num--;
		}

	if(ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].last_write_page>=ssd->parameter->page_block)
	{
		printf("BBB error! the last write page larger than 64!!\n");
		while(1){}
	}

	if(ssd->dram->map->map_entry[sub->lpn].state==0)                                          /*this is the first logical page*/
	{
		ssd->dram->map->map_entry[sub->lpn].pn=find_ppn(ssd,channel,chip,die,plane,block,page);
		ssd->dram->map->map_entry[sub->lpn].state=sub->state;
	}
	else                                                                                      /* Invalidate the previously mapped physical page. */
	{
		ppn=ssd->dram->map->map_entry[sub->lpn].pn;
		location=find_location(ssd,ppn);
		ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].blk_head[location->block].page_head[location->page].valid_state=0;        // An invalid page has no valid or free sectors.
		ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].blk_head[location->block].page_head[location->page].free_state=0;         // An invalid page has no valid or free sectors.
		ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].blk_head[location->block].page_head[location->page].lpn=0;
		ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].blk_head[location->block].invalid_page_num++;
		if((location->page)%2==0){
			ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].blk_head[location->block].invalid_lsb_num++;
			}
		if (ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].blk_head[location->block].invalid_page_num==ssd->parameter->page_block)    // Queue a direct erase when the whole block is invalid.
		{
			new_direct_erase=(struct direct_erase *)malloc(sizeof(struct direct_erase));
			alloc_assert(new_direct_erase,"new_direct_erase");
			memset(new_direct_erase,0, sizeof(struct direct_erase));

			new_direct_erase->block=location->block;
			new_direct_erase->next_node=NULL;
			direct_erase_node=ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].erase_node;
			if (direct_erase_node==NULL)
			{
				ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].erase_node=new_direct_erase;
			} 
			else
			{
				new_direct_erase->next_node=ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].erase_node;
				ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].erase_node=new_direct_erase;
			}
		}
		free(location);
		location=NULL;
		ssd->dram->map->map_entry[sub->lpn].pn=find_ppn(ssd,channel,chip,die,plane,block,page);
		ssd->dram->map->map_entry[sub->lpn].state=(ssd->dram->map->map_entry[sub->lpn].state|sub->state);
	}

	sub->ppn=ssd->dram->map->map_entry[sub->lpn].pn;
	sub->location->channel=channel;
	sub->location->chip=chip;
	sub->location->die=die;
	sub->location->plane=plane;
	sub->location->block=block;
	sub->location->page=page;
	
	ssd->program_count++;
	ssd->channel_head[channel].program_count++;
	ssd->channel_head[channel].chip_head[chip].program_count++;
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].free_page--;
	if(page%2==0){
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].free_lsb_num--;
		ssd->free_lsb_count--;
		}
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].page_head[page].lpn=sub->lpn;	
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].page_head[page].valid_state=sub->state;
	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].page_head[page].free_state=((~(sub->state))&full_page);
	ssd->write_flash_count++;

	return ssd;
}


/* Advance a plane's write position by consuming pages up to the target offset. */
struct ssd_info *make_same_level(struct ssd_info *ssd,unsigned int channel,unsigned int chip,unsigned int die,unsigned int plane,unsigned int block,unsigned int aim_page)
{
	int i=0,step,page;
	struct direct_erase *new_direct_erase,*direct_erase_node;

	page=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].last_write_page+1;                  /* Start at the next page in program order. */
	step=aim_page-page;
	while (i<step)
	{
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].page_head[page+i].valid_state=0;     /* Mark skipped pages as programmed and invalid. */
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].page_head[page+i].free_state=0;      /* Mark skipped pages as programmed and invalid. */
		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].page_head[page+i].lpn=0;

		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].invalid_page_num++;

		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].free_page_num--;

		ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].free_page--;
		i++;
	}

	ssd->waste_page_count+=step;

	ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].last_write_page=aim_page-1;

	if (ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].invalid_page_num==ssd->parameter->page_block)    /* Queue the block for direct erase if all its pages are invalid. */
	{
		new_direct_erase=(struct direct_erase *)malloc(sizeof(struct direct_erase));
		alloc_assert(new_direct_erase,"new_direct_erase");
		memset(new_direct_erase,0, sizeof(struct direct_erase));

		direct_erase_node=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].erase_node;
		if (direct_erase_node==NULL)
		{
			ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].erase_node=new_direct_erase;
		} 
		else
		{
			new_direct_erase->next_node=ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].erase_node;
			ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].erase_node=new_direct_erase;
		}
	}

	if(ssd->channel_head[channel].chip_head[chip].die_head[die].plane_head[plane].blk_head[block].last_write_page>=ssd->parameter->page_block)
		{
		printf("CCC error! the last write page larger than 64!!\n");
		while(1){}
		}

	return ssd;
}


/* Compute service times and schedule the channel, chip and subrequest state
 * transitions. */
struct ssd_info *compute_serve_time(struct ssd_info *ssd,unsigned int channel,unsigned int chip,unsigned int die,struct sub_request **subs, unsigned int subs_count,unsigned int command)
{
	unsigned int i=0;
	unsigned int max_subs_num=0;
	struct sub_request *sub=NULL,*p=NULL;
	struct sub_request * last_sub=NULL;
	max_subs_num=ssd->parameter->die_chip*ssd->parameter->plane_die;

	if((command==INTERLEAVE_TWO_PLANE)||(command==COPY_BACK))
	{
		for(i=0;i<max_subs_num;i++)
		{
			if(subs[i]!=NULL)
			{
				last_sub=subs[i];
				subs[i]->current_state=SR_W_TRANSFER;
				subs[i]->current_time=ssd->current_time;
				subs[i]->next_state=SR_COMPLETE;
				subs[i]->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+(subs[i]->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
				subs[i]->complete_time=subs[i]->next_state_predict_time;

				delete_from_channel(ssd,channel,subs[i]);
			}
		}
		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=last_sub->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;										
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;	
	}
	else if(command==TWO_PLANE)
	{
		for(i=0;i<max_subs_num;i++)
		{
			if(subs[i]!=NULL)
			{
				
				subs[i]->current_state=SR_W_TRANSFER;
				if(last_sub==NULL)
				{
					subs[i]->current_time=ssd->current_time;
				}
				else
				{
					subs[i]->current_time=last_sub->complete_time+ssd->parameter->time_characteristics.tDBSY;
				}
				
				subs[i]->next_state=SR_COMPLETE;
				subs[i]->next_state_predict_time=subs[i]->current_time+7*ssd->parameter->time_characteristics.tWC+(subs[i]->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
				subs[i]->complete_time=subs[i]->next_state_predict_time;
				last_sub=subs[i];

				delete_from_channel(ssd,channel,subs[i]);
			}
		}
		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=last_sub->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;										
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;
	}
	else if(command==INTERLEAVE)
	{
		for(i=0;i<max_subs_num;i++)
		{
			if(subs[i]!=NULL)
			{
				
				subs[i]->current_state=SR_W_TRANSFER;
				if(last_sub==NULL)
				{
					subs[i]->current_time=ssd->current_time;
				}
				else
				{
					subs[i]->current_time=last_sub->complete_time;
				}
				subs[i]->next_state=SR_COMPLETE;
				subs[i]->next_state_predict_time=subs[i]->current_time+7*ssd->parameter->time_characteristics.tWC+(subs[i]->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
				subs[i]->complete_time=subs[i]->next_state_predict_time;
				last_sub=subs[i];

				delete_from_channel(ssd,channel,subs[i]);
			}
		}
		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=last_sub->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;										
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;
	}
	else if(command==NORMAL)
	{
		subs[0]->current_state=SR_W_TRANSFER;
		subs[0]->current_time=ssd->current_time;
		subs[0]->next_state=SR_COMPLETE;
		subs[0]->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+(subs[0]->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		subs[0]->complete_time=subs[0]->next_state_predict_time;

		delete_from_channel(ssd,channel,subs[0]);

		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=subs[0]->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;
		int new_ppn;
		new_ppn=subs[0]->ppn;
	}
	else
	{
		return NULL;
	}
	
	return ssd;

}


/* Unlink a write from its placement queue after scheduling it. */
struct ssd_info *delete_from_channel(struct ssd_info *ssd,unsigned int channel,struct sub_request * sub_req)
{
	struct sub_request *sub,*p;
    
	/* Fully dynamic writes use the global queue. Other writes use their channel queue. */
	if ((ssd->parameter->allocation_scheme==0)&&(ssd->parameter->dynamic_allocation==0))    
	{
		sub=ssd->subs_w_head;
	} 
	else
	{
		sub=ssd->channel_head[channel].subs_w_head;
	}
	p=sub;

	while (sub!=NULL)
	{
		if (sub==sub_req)
		{
			if ((ssd->parameter->allocation_scheme==0)&&(ssd->parameter->dynamic_allocation==0))
			{
				if(ssd->parameter->ad_priority2==0)
				{
					ssd->real_time_subreq--;
				}
				
				if (sub==ssd->subs_w_head)                                                     /* Remove the head subrequest. */
				{
					if (ssd->subs_w_head!=ssd->subs_w_tail)
					{
						ssd->subs_w_head=sub->next_node;
						sub=ssd->subs_w_head;
						continue;
					} 
					else
					{
						ssd->subs_w_head=NULL;
						ssd->subs_w_tail=NULL;
						p=NULL;
						break;
					}
				}//if (sub==ssd->subs_w_head) 
				else
				{
					if (sub->next_node!=NULL)
					{
						p->next_node=sub->next_node;
						sub=p->next_node;
						continue;
					} 
					else
					{
						ssd->subs_w_tail=p;
						ssd->subs_w_tail->next_node=NULL;
						break;
					}
				}
			}//if ((ssd->parameter->allocation_scheme==0)&&(ssd->parameter->dynamic_allocation==0)) 
			else
			{
				if (sub==ssd->channel_head[channel].subs_w_head)                               /* Handle removal of the write-queue head. */
				{
					if (ssd->channel_head[channel].subs_w_head!=ssd->channel_head[channel].subs_w_tail)
					{
						ssd->channel_head[channel].subs_w_head=sub->next_node;
						sub=ssd->channel_head[channel].subs_w_head;
                        ssd->channel_head[channel].write_queue_length--;
						continue;;
					} 
					else
					{
						ssd->channel_head[channel].subs_w_head=NULL;
						ssd->channel_head[channel].subs_w_tail=NULL;
						p=NULL;
                        ssd->channel_head[channel].write_queue_length--;
						break;
					}
				}//if (sub==ssd->channel_head[channel].subs_w_head)
				else
				{
					if (sub->next_node!=NULL)
					{
						p->next_node=sub->next_node;
						sub=p->next_node;
                        ssd->channel_head[channel].write_queue_length--;
						continue;
					} 
					else
					{
						ssd->channel_head[channel].subs_w_tail=p;
						ssd->channel_head[channel].subs_w_tail->next_node=NULL;
                        ssd->channel_head[channel].write_queue_length--;
						break;
					}
				}//else
			}//else
		}//if (sub==sub_req)
		p=sub;
		sub=sub->next_node;
	}//while (sub!=NULL)

	return ssd;
}


struct ssd_info *un_greed_interleave_copyback(struct ssd_info *ssd,unsigned int channel,unsigned int chip,unsigned int die,struct sub_request *sub1,struct sub_request *sub2)
{
	unsigned int old_ppn1,ppn1,old_ppn2,ppn2,greed_flag=0;

	old_ppn1=ssd->dram->map->map_entry[sub1->lpn].pn;
	get_ppn(ssd,channel,chip,die,sub1->location->plane,sub1);                                  /* Allocate the destination on the selected plane and check whether copyback is possible. */
	ppn1=sub1->ppn;

	old_ppn2=ssd->dram->map->map_entry[sub2->lpn].pn;
	get_ppn(ssd,channel,chip,die,sub2->location->plane,sub2);                                  /* Allocate the destination on the selected plane and check whether copyback is possible. */
	ppn2=sub2->ppn;

	if ((old_ppn1%2==ppn1%2)&&(old_ppn2%2==ppn2%2))
	{
		ssd->copy_back_count++;
		ssd->copy_back_count++;

		sub1->current_state=SR_W_TRANSFER;
		sub1->current_time=ssd->current_time;
		sub1->next_state=SR_COMPLETE;
		sub1->next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+(sub1->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		sub1->complete_time=sub1->next_state_predict_time;

		sub2->current_state=SR_W_TRANSFER;
		sub2->current_time=sub1->complete_time;
		sub2->next_state=SR_COMPLETE;
		sub2->next_state_predict_time=sub2->current_time+14*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+(sub2->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		sub2->complete_time=sub2->next_state_predict_time;

		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=sub2->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;										
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;

		delete_from_channel(ssd,channel,sub1);
		delete_from_channel(ssd,channel,sub2);
	} //if ((old_ppn1%2==ppn1%2)&&(old_ppn2%2==ppn2%2))
	else if ((old_ppn1%2==ppn1%2)&&(old_ppn2%2!=ppn2%2))
	{
		ssd->interleave_count--;
		ssd->copy_back_count++;

		sub1->current_state=SR_W_TRANSFER;
		sub1->current_time=ssd->current_time;
		sub1->next_state=SR_COMPLETE;
		sub1->next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+(sub1->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		sub1->complete_time=sub1->next_state_predict_time;

		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=sub1->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;										
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;

		delete_from_channel(ssd,channel,sub1);
	}//else if ((old_ppn1%2==ppn1%2)&&(old_ppn2%2!=ppn2%2))
	else if ((old_ppn1%2!=ppn1%2)&&(old_ppn2%2==ppn2%2))
	{
		ssd->interleave_count--;
		ssd->copy_back_count++;

		sub2->current_state=SR_W_TRANSFER;
		sub2->current_time=ssd->current_time;
		sub2->next_state=SR_COMPLETE;
		sub2->next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+(sub2->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		sub2->complete_time=sub2->next_state_predict_time;

		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=sub2->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;										
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;

		delete_from_channel(ssd,channel,sub2);
	}//else if ((old_ppn1%2!=ppn1%2)&&(old_ppn2%2==ppn2%2))
	else
	{
		ssd->interleave_count--;

		sub1->current_state=SR_W_TRANSFER;
		sub1->current_time=ssd->current_time;
		sub1->next_state=SR_COMPLETE;
		sub1->next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+2*(ssd->parameter->subpage_page*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		sub1->complete_time=sub1->next_state_predict_time;

		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=sub1->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;										
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;

		delete_from_channel(ssd,channel,sub1);
	}//else

	return ssd;
}


struct ssd_info *un_greed_copyback(struct ssd_info *ssd,unsigned int channel,unsigned int chip,unsigned int die,struct sub_request *sub1)
{
	unsigned int old_ppn,ppn;

	old_ppn=ssd->dram->map->map_entry[sub1->lpn].pn;
	get_ppn(ssd,channel,chip,die,0,sub1);                                                     /* Allocate the destination on the selected plane and check whether copyback is possible. */
	ppn=sub1->ppn;
	
	if (old_ppn%2==ppn%2)
	{
		ssd->copy_back_count++;
		sub1->current_state=SR_W_TRANSFER;
		sub1->current_time=ssd->current_time;
		sub1->next_state=SR_COMPLETE;
		sub1->next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+(sub1->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		sub1->complete_time=sub1->next_state_predict_time;

		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=sub1->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;										
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;
	}//if (old_ppn%2==ppn%2)
	else
	{
		sub1->current_state=SR_W_TRANSFER;
		sub1->current_time=ssd->current_time;
		sub1->next_state=SR_COMPLETE;
		sub1->next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC+ssd->parameter->time_characteristics.tR+2*(ssd->parameter->subpage_page*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
		sub1->complete_time=sub1->next_state_predict_time;

		ssd->channel_head[channel].current_state=CHANNEL_TRANSFER;										
		ssd->channel_head[channel].current_time=ssd->current_time;										
		ssd->channel_head[channel].next_state=CHANNEL_IDLE;										
		ssd->channel_head[channel].next_state_predict_time=sub1->complete_time;

		ssd->channel_head[channel].chip_head[chip].current_state=CHIP_WRITE_BUSY;										
		ssd->channel_head[channel].chip_head[chip].current_time=ssd->current_time;									
		ssd->channel_head[channel].chip_head[chip].next_state=CHIP_IDLE;										
		ssd->channel_head[channel].chip_head[chip].next_state_predict_time=ssd->channel_head[channel].next_state_predict_time+ssd->parameter->time_characteristics.tPROG;
	}//else

	delete_from_channel(ssd,channel,sub1);

	return ssd;
}


/* Search subsequent reads for a two-plane or interleaved partner for the first read. */
struct sub_request *find_interleave_twoplane_page(struct ssd_info *ssd, struct sub_request *one_page,unsigned int command)
{
	struct sub_request *two_page;

	if (one_page->current_state!=SR_WAIT)
	{
		return NULL;                                                            
	}
	if (((ssd->channel_head[one_page->location->channel].chip_head[one_page->location->chip].current_state==CHIP_IDLE)||((ssd->channel_head[one_page->location->channel].chip_head[one_page->location->chip].next_state==CHIP_IDLE)&&
		(ssd->channel_head[one_page->location->channel].chip_head[one_page->location->chip].next_state_predict_time<=ssd->current_time))))
	{
		two_page=one_page->next_node;
		if(command==TWO_PLANE)
		{
			while (two_page!=NULL)
		    {
				if (two_page->current_state!=SR_WAIT)
				{
					two_page=two_page->next_node;
				}
				else if ((one_page->location->chip==two_page->location->chip)&&(one_page->location->die==two_page->location->die)&&(one_page->location->block==two_page->location->block)&&(one_page->location->page==two_page->location->page))
				{
					if (one_page->location->plane!=two_page->location->plane)
					{
						return two_page;                                                       /* Return the compatible two-plane read. */
					}
					else
					{
						two_page=two_page->next_node;
					}
				}
				else
				{
					two_page=two_page->next_node;
				}
		     }//while (two_page!=NULL)
		    if (two_page==NULL)                                                               /* No two-plane partner was found for this read. */
		    {
				return NULL;
			}
		}//if(command==TWO_PLANE)
		else if(command==INTERLEAVE)
		{
			while (two_page!=NULL)
		    {
				if (two_page->current_state!=SR_WAIT)
				{
					two_page=two_page->next_node;
				}
				else if ((one_page->location->chip==two_page->location->chip)&&(one_page->location->die!=two_page->location->die))
				{
					return two_page;                                                           /* Return the compatible interleaved read. */
				}
				else
				{
					two_page=two_page->next_node;
				}
		     }
		    if (two_page==NULL)                                                                /* No interleaved partner was found for this read. */
		    {
				return NULL;
			}//while (two_page!=NULL)
		}//else if(command==INTERLEAVE)
		
	} 
	{
		return NULL;
	}
}


/* Select a pair of waiting reads for an advanced command. */
int find_interleave_twoplane_sub_request(struct ssd_info * ssd, unsigned int channel,struct sub_request * sub_request_one,struct sub_request * sub_request_two,unsigned int command)
{
	sub_request_one=ssd->channel_head[channel].subs_r_head;
	while (sub_request_one!=NULL)
	{
		sub_request_two=find_interleave_twoplane_page(ssd,sub_request_one,command);                /* Look for a partner compatible with the requested read command. */
		if (sub_request_two==NULL)
		{
			sub_request_one=sub_request_one->next_node;
		}
		else if (sub_request_two!=NULL)                                                            /* A compatible two-plane read pair was found. */
		{
			break;
		}
	}

	if (sub_request_two!=NULL)
	{
		if (ssd->request_queue!=ssd->request_tail)      
		{                                                                                         /* Handle the interleaved read pair. */
			if ((ssd->request_queue->lsn-ssd->parameter->subpage_page)<(sub_request_one->lpn*ssd->parameter->subpage_page))  
			{
				if ((ssd->request_queue->lsn+ssd->request_queue->size+ssd->parameter->subpage_page)>(sub_request_one->lpn*ssd->parameter->subpage_page))
				{
				}
				else
				{
					sub_request_two=NULL;
				}
			}
			else
			{
				sub_request_two=NULL;
			}
		}//if (ssd->request_queue!=ssd->request_tail) 
	}//if (sub_request_two!=NULL)

	if(sub_request_two!=NULL)
	{
		return SUCCESS;
	}
	else
	{
		return FAILURE;
	}

}


Status go_one_step(struct ssd_info * ssd, struct sub_request * sub1,struct sub_request *sub2, unsigned int aim_state,unsigned int command)
{
	unsigned int i=0,j=0,k=0,m=0;
	long long Time=0;
	struct sub_request * sub=NULL ; 
	struct sub_request * sub_twoplane_one=NULL, * sub_twoplane_two=NULL;
	struct sub_request * sub_interleave_one=NULL, * sub_interleave_two=NULL;
	struct local * location=NULL;
	if(sub1==NULL)
	{
		return ERROR;
	}

	if(command==NORMAL)
	{
		sub=sub1;
		location=sub1->location;
		switch(aim_state)						
		{	
			case SR_R_READ:// Begin the flash read.
			{   
				/* Schedule the transition from chip read-busy to data transfer. */
				sub->current_time=ssd->current_time;
				sub->current_state=SR_R_READ;
				sub->next_state=SR_R_DATA_TRANSFER;
				sub->next_state_predict_time=ssd->current_time+ssd->parameter->time_characteristics.tR;//data transfer from cell to register

				ssd->channel_head[location->channel].chip_head[location->chip].current_state=CHIP_READ_BUSY;
				ssd->channel_head[location->channel].chip_head[location->chip].current_time=ssd->current_time;
				ssd->channel_head[location->channel].chip_head[location->chip].next_state=CHIP_DATA_TRANSFER;
				ssd->channel_head[location->channel].chip_head[location->chip].next_state_predict_time=ssd->current_time+ssd->parameter->time_characteristics.tR;

				break;
			}
			case SR_R_C_A_TRANSFER:
			{
				ssd->channelWorkload[sub->location->channel]++;
				sub->current_time=ssd->current_time;	
				
				sub->current_state=SR_R_C_A_TRANSFER;									
				sub->next_state=SR_R_READ;									
				sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC;	//write cycle time
				sub->begin_time=ssd->current_time;

				ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].add_reg_ppn=sub->ppn;
				ssd->read_count++;
				ssd->read3++;
				ssd->channel_head[location->channel].current_state=CHANNEL_C_A_TRANSFER;
				ssd->channel_head[location->channel].current_time=ssd->current_time;										
				ssd->channel_head[location->channel].next_state=CHANNEL_IDLE;								
				ssd->channel_head[location->channel].next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC;

				ssd->channel_head[location->channel].chip_head[location->chip].current_state=CHIP_C_A_TRANSFER;
				ssd->channel_head[location->channel].chip_head[location->chip].current_time=ssd->current_time;						
				ssd->channel_head[location->channel].chip_head[location->chip].next_state=CHIP_READ_BUSY;							
				ssd->channel_head[location->channel].chip_head[location->chip].next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC;
				break;
			
			}
			case SR_R_DATA_TRANSFER:
			{
				sub->current_time=ssd->current_time;					
				sub->current_state=SR_R_DATA_TRANSFER;
				sub->next_state=SR_COMPLETE;				
				sub->next_state_predict_time=ssd->current_time+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tRC;	//read cycle time
				sub->complete_time=sub->next_state_predict_time;

				ssd->channel_head[location->channel].current_state=CHANNEL_DATA_TRANSFER;		
				ssd->channel_head[location->channel].current_time=ssd->current_time;		
				ssd->channel_head[location->channel].next_state=CHANNEL_IDLE;	
				ssd->channel_head[location->channel].next_state_predict_time=sub->next_state_predict_time;

				ssd->channel_head[location->channel].chip_head[location->chip].current_state=CHIP_DATA_TRANSFER;				
				ssd->channel_head[location->channel].chip_head[location->chip].current_time=ssd->current_time;			
				ssd->channel_head[location->channel].chip_head[location->chip].next_state=CHIP_IDLE;			
				ssd->channel_head[location->channel].chip_head[location->chip].next_state_predict_time=sub->next_state_predict_time;

				ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].add_reg_ppn=-1;

				break;
			}
			case SR_W_TRANSFER:
			{
				sub->current_time=ssd->current_time;
				sub->current_state=SR_W_TRANSFER;
				sub->next_state=SR_COMPLETE;
                //current time + 7*write cycle time + sub size*write cycle time
				sub->next_state_predict_time=ssd->current_time+7*ssd->parameter->time_characteristics.tWC+(sub->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tWC;
				Time=sub->next_state_predict_time;
				
				ssd->channel_head[location->channel].current_state=CHANNEL_TRANSFER;
				ssd->channel_head[location->channel].current_time=ssd->current_time;
				ssd->channel_head[location->channel].next_state=CHANNEL_IDLE;
				ssd->channel_head[location->channel].next_state_predict_time=Time;

				ssd->channel_head[location->channel].chip_head[location->chip].current_state=CHIP_WRITE_BUSY;
				ssd->channel_head[location->channel].chip_head[location->chip].current_time=ssd->current_time;
				ssd->channel_head[location->channel].chip_head[location->chip].next_state=CHIP_IDLE;
				//current time + 7*write cycle time + sub size*write cycle time + program time
				ssd->channel_head[location->channel].chip_head[location->chip].next_state_predict_time=Time+ssd->parameter->time_characteristics.tPROG;

				sub->next_state_predict_time=ssd->channel_head[location->channel].chip_head[location->chip].next_state_predict_time;
				sub->complete_time=sub->next_state_predict_time;

                //====================patch===========================
                if(sub->pop_patch >=0){
                    if(sub->sub_id == 1){
                        int a = 0;
                    }
                    int patch_ID = sub->pop_patch;
                    update_patch_info(ssd,patch_ID);
                    if(sub->first_write == 1){
                        del_processing_backup_sub(ssd,sub);
                        update_backup_sub(ssd,sub);
                    }
                    if(ssd->round_time == 0){
                        ssd->round_time = ssd->current_time;
                    }else if(ssd->current_time - ssd->round_time > 2000000000){
                        unsigned int total_blocked = ssd->dram->SSD1_buffer->per_round_blocked_count +  ssd->dram->SSD2_buffer->per_round_blocked_count +
                        ssd->dram->SSD3_buffer->per_round_blocked_count + ssd->dram->SSD4_buffer->per_round_blocked_count;
                        if(total_blocked > 0){
                            ssd->round_time = ssd->current_time;
                            ssd->dram->SSD1_buffer->per_round_blocked_count = 0;
                            ssd->dram->SSD2_buffer->per_round_blocked_count = 0;
                            ssd->dram->SSD3_buffer->per_round_blocked_count = 0;
                            ssd->dram->SSD4_buffer->per_round_blocked_count = 0;
                        }
                    }

                    
                    int ssd_id = sub->location->channel;
                    unsigned int service_time = sub->complete_time-sub->begin_time;
                    if(ssd_id == 0){
                        if(service_time > 0){
                            ssd->dram->SSD1_buffer->total_time_service_sub += service_time;
                            fprintf(ssd->motivate3,"1,%llu\n",ssd->dram->SSD1_buffer->total_time_service_sub);
                            ssd->dram->SSD1_buffer->total_sub_count++;
                        }else{
                            abort();
                        }
                    }else if(ssd_id == 1){
                        if(service_time > 0){
                            ssd->dram->SSD2_buffer->total_time_service_sub += service_time;
                            fprintf(ssd->motivate3,"2,%llu\n",ssd->dram->SSD2_buffer->total_time_service_sub);
                            ssd->dram->SSD2_buffer->total_sub_count++;
                        }else{
                            abort();
                        }
                    }else if(ssd_id == 2){
                        if(service_time > 0){
                            ssd->dram->SSD3_buffer->total_time_service_sub += service_time;
                            fprintf(ssd->motivate3,"3,%llu\n",ssd->dram->SSD3_buffer->total_time_service_sub);
                            ssd->dram->SSD3_buffer->total_sub_count++;
                        }else{
                            abort();
                        }
                    }else if(ssd_id == 3){
                        if(service_time > 0){
                            ssd->dram->SSD4_buffer->total_time_service_sub += service_time;
                            fprintf(ssd->motivate3,"4,%llu\n",ssd->dram->SSD4_buffer->total_time_service_sub);
                            ssd->dram->SSD4_buffer->total_sub_count++;
                        }else{
                            abort();
                        }
                    }
                    if(sub->req != NULL){
                        struct sub_request *pre = sub->req->subs;
                        struct sub_request *current = NULL;
                        struct request *last_sub_req = sub->req;
                        sub->req->all--;
                        sub->req->now--;
                        sub->req->temp_time = sub->complete_time;
                        sub->req->new_write_flag = 0;
                        if(sub->complete_time > sub->req->last_sub_complete_time){
                            sub->req->last_sub_complete_time = sub->complete_time;
                        }
                        if(sub->req->all == 1){
                            sub->req->pre_complete_time = sub->complete_time;
                        }
                        if(sub->req->all == 0){    // Record which SSD completed the request's last subrequest.
                            int ssd_num = sub->location->channel;
                            int64_t blocked_time = sub->complete_time - sub->req->pre_complete_time;
                            int64_t pre_sub_time = 0;
                            int64_t last_sub_time = 0;
                            int64_t req_time = 0;
                            if(blocked_time < 0){
                                req_time = sub->req->pre_complete_time - sub->req->time;
                                blocked_time =  sub->req->pre_complete_time - sub->complete_time;
//                                fprintf(ssd->statisticfile,"blocked_time_ratio:%f\n",(double)blocked_time/req_time);
                            }else{
                                req_time = sub->complete_time - sub->req->time;
                                blocked_time =  sub->complete_time - sub->req->pre_complete_time;
//                                fprintf(ssd->statisticfile,"blocked_time_ratio:%f\n",(double)blocked_time/req_time);
                            }
                            if(ssd_num == 0){
                                ssd->dram->SSD1_buffer->Last_blocked_sub_count++;
                            }else if(ssd_num == 1){
                                ssd->dram->SSD2_buffer->Last_blocked_sub_count++;
                            }else if(ssd_num == 2){
                                ssd->dram->SSD3_buffer->Last_blocked_sub_count++;
                            }else if(ssd_num == 3){
                                ssd->dram->SSD4_buffer->Last_blocked_sub_count++;
                            }
                        }
                    }
                    else{
                        struct local* temp_local = sub->location;
                        free(temp_local);
                        free(sub);
                    }
                }
                //======================================================

			}
			default :  return ERROR;
			
		}//switch(aim_state)	
	}//if(command==NORMAL)
	else if(command==TWO_PLANE)
	{
		if((sub1==NULL)||(sub2==NULL))
		{
			return ERROR;
		}
		sub_twoplane_one=sub1;
		sub_twoplane_two=sub2;
		location=sub1->location;
		
		switch(aim_state)						
		{	
			case SR_R_C_A_TRANSFER:
			{
				sub_twoplane_one->current_time=ssd->current_time;									
				sub_twoplane_one->current_state=SR_R_C_A_TRANSFER;									
				sub_twoplane_one->next_state=SR_R_READ;									
				sub_twoplane_one->next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC;									
				sub_twoplane_one->begin_time=ssd->current_time;

				ssd->channel_head[sub_twoplane_one->location->channel].chip_head[sub_twoplane_one->location->chip].die_head[sub_twoplane_one->location->die].plane_head[sub_twoplane_one->location->plane].add_reg_ppn=sub_twoplane_one->ppn;
				ssd->read_count++;

				sub_twoplane_two->current_time=ssd->current_time;									
				sub_twoplane_two->current_state=SR_R_C_A_TRANSFER;									
				sub_twoplane_two->next_state=SR_R_READ;									
				sub_twoplane_two->next_state_predict_time=sub_twoplane_one->next_state_predict_time;									
				sub_twoplane_two->begin_time=ssd->current_time;

				ssd->channel_head[sub_twoplane_two->location->channel].chip_head[sub_twoplane_two->location->chip].die_head[sub_twoplane_two->location->die].plane_head[sub_twoplane_two->location->plane].add_reg_ppn=sub_twoplane_two->ppn;
				ssd->read_count++;
				ssd->m_plane_read_count++;

				ssd->channel_head[location->channel].current_state=CHANNEL_C_A_TRANSFER;									
				ssd->channel_head[location->channel].current_time=ssd->current_time;										
				ssd->channel_head[location->channel].next_state=CHANNEL_IDLE;								
				ssd->channel_head[location->channel].next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC;

				ssd->channel_head[location->channel].chip_head[location->chip].current_state=CHIP_C_A_TRANSFER;								
				ssd->channel_head[location->channel].chip_head[location->chip].current_time=ssd->current_time;						
				ssd->channel_head[location->channel].chip_head[location->chip].next_state=CHIP_READ_BUSY;							
				ssd->channel_head[location->channel].chip_head[location->chip].next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC;

				
				break;
			}
			case SR_R_DATA_TRANSFER:
			{
				sub_twoplane_one->current_time=ssd->current_time;					
				sub_twoplane_one->current_state=SR_R_DATA_TRANSFER;		
				sub_twoplane_one->next_state=SR_COMPLETE;				
				sub_twoplane_one->next_state_predict_time=ssd->current_time+(sub_twoplane_one->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tRC;			
				sub_twoplane_one->complete_time=sub_twoplane_one->next_state_predict_time;
				
				sub_twoplane_two->current_time=sub_twoplane_one->next_state_predict_time;					
				sub_twoplane_two->current_state=SR_R_DATA_TRANSFER;		
				sub_twoplane_two->next_state=SR_COMPLETE;				
				sub_twoplane_two->next_state_predict_time=sub_twoplane_two->current_time+(sub_twoplane_two->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tRC;			
				sub_twoplane_two->complete_time=sub_twoplane_two->next_state_predict_time;
				
				ssd->channel_head[location->channel].current_state=CHANNEL_DATA_TRANSFER;		
				ssd->channel_head[location->channel].current_time=ssd->current_time;		
				ssd->channel_head[location->channel].next_state=CHANNEL_IDLE;	
				ssd->channel_head[location->channel].next_state_predict_time=sub_twoplane_one->next_state_predict_time;

				ssd->channel_head[location->channel].chip_head[location->chip].current_state=CHIP_DATA_TRANSFER;				
				ssd->channel_head[location->channel].chip_head[location->chip].current_time=ssd->current_time;			
				ssd->channel_head[location->channel].chip_head[location->chip].next_state=CHIP_IDLE;			
				ssd->channel_head[location->channel].chip_head[location->chip].next_state_predict_time=sub_twoplane_one->next_state_predict_time;

				ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].add_reg_ppn=-1;
			
				break;
			}
			default :  return ERROR;
		}//switch(aim_state)	
	}//else if(command==TWO_PLANE)
	else if(command==INTERLEAVE)
	{
		if((sub1==NULL)||(sub2==NULL))
		{
			return ERROR;
		}
		sub_interleave_one=sub1;
		sub_interleave_two=sub2;
		location=sub1->location;
		
		switch(aim_state)						
		{	
			case SR_R_C_A_TRANSFER:
			{
				sub_interleave_one->current_time=ssd->current_time;									
				sub_interleave_one->current_state=SR_R_C_A_TRANSFER;									
				sub_interleave_one->next_state=SR_R_READ;									
				sub_interleave_one->next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC;									
				sub_interleave_one->begin_time=ssd->current_time;

				ssd->channel_head[sub_interleave_one->location->channel].chip_head[sub_interleave_one->location->chip].die_head[sub_interleave_one->location->die].plane_head[sub_interleave_one->location->plane].add_reg_ppn=sub_interleave_one->ppn;
				ssd->read_count++;

				sub_interleave_two->current_time=ssd->current_time;									
				sub_interleave_two->current_state=SR_R_C_A_TRANSFER;									
				sub_interleave_two->next_state=SR_R_READ;									
				sub_interleave_two->next_state_predict_time=sub_interleave_one->next_state_predict_time;									
				sub_interleave_two->begin_time=ssd->current_time;

				ssd->channel_head[sub_interleave_two->location->channel].chip_head[sub_interleave_two->location->chip].die_head[sub_interleave_two->location->die].plane_head[sub_interleave_two->location->plane].add_reg_ppn=sub_interleave_two->ppn;
				ssd->read_count++;
				ssd->interleave_read_count++;

				ssd->channel_head[location->channel].current_state=CHANNEL_C_A_TRANSFER;									
				ssd->channel_head[location->channel].current_time=ssd->current_time;										
				ssd->channel_head[location->channel].next_state=CHANNEL_IDLE;								
				ssd->channel_head[location->channel].next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC;

				ssd->channel_head[location->channel].chip_head[location->chip].current_state=CHIP_C_A_TRANSFER;								
				ssd->channel_head[location->channel].chip_head[location->chip].current_time=ssd->current_time;						
				ssd->channel_head[location->channel].chip_head[location->chip].next_state=CHIP_READ_BUSY;							
				ssd->channel_head[location->channel].chip_head[location->chip].next_state_predict_time=ssd->current_time+14*ssd->parameter->time_characteristics.tWC;
				
				break;
						
			}
			case SR_R_DATA_TRANSFER:
			{
				sub_interleave_one->current_time=ssd->current_time;					
				sub_interleave_one->current_state=SR_R_DATA_TRANSFER;		
				sub_interleave_one->next_state=SR_COMPLETE;				
				sub_interleave_one->next_state_predict_time=ssd->current_time+(sub_interleave_one->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tRC;			
				sub_interleave_one->complete_time=sub_interleave_one->next_state_predict_time;
				
				sub_interleave_two->current_time=sub_interleave_one->next_state_predict_time;					
				sub_interleave_two->current_state=SR_R_DATA_TRANSFER;		
				sub_interleave_two->next_state=SR_COMPLETE;				
				sub_interleave_two->next_state_predict_time=sub_interleave_two->current_time+(sub_interleave_two->size*ssd->parameter->subpage_capacity)*ssd->parameter->time_characteristics.tRC;			
				sub_interleave_two->complete_time=sub_interleave_two->next_state_predict_time;

				ssd->channel_head[location->channel].current_state=CHANNEL_DATA_TRANSFER;		
				ssd->channel_head[location->channel].current_time=ssd->current_time;		
				ssd->channel_head[location->channel].next_state=CHANNEL_IDLE;	
				ssd->channel_head[location->channel].next_state_predict_time=sub_interleave_two->next_state_predict_time;

				ssd->channel_head[location->channel].chip_head[location->chip].current_state=CHIP_DATA_TRANSFER;				
				ssd->channel_head[location->channel].chip_head[location->chip].current_time=ssd->current_time;			
				ssd->channel_head[location->channel].chip_head[location->chip].next_state=CHIP_IDLE;			
				ssd->channel_head[location->channel].chip_head[location->chip].next_state_predict_time=sub_interleave_two->next_state_predict_time;

				ssd->channel_head[location->channel].chip_head[location->chip].die_head[location->die].plane_head[location->plane].add_reg_ppn=-1;
				
				break;
			}
			default :  return ERROR;	
		}//switch(aim_state)				
	}//else if(command==INTERLEAVE)
	else
	{
		printf("\nERROR: Unexpected command !\n" );
		return ERROR;
	}

	return SUCCESS;
}