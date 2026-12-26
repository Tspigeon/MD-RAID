/*****************************************************************************************************************************
This project was supported by the National Basic Research 973 Program of China under Grant No.2011CB302301
Huazhong University of Science and Technology (HUST)   Wuhan National Laboratory for Optoelectronics

File: initialize.h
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
#ifndef INITIALIZE_H
#define INITIALIZE_H 

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <ctype.h>
#include <sys/types.h>
//#include "avlTree.h"


typedef struct _HASH_NODE_
{
	struct _HASH_NODE_ *next;
}HASH_NODE;

#define STRIPENUM 4

#define SECTOR 512
#define BUFSIZE 200

#define DYNAMIC_ALLOCATION 0
#define STATIC_ALLOCATION 1

#define INTERLEAVE 0
#define TWO_PLANE 1

#define NORMAL    2
#define INTERLEAVE_TWO_PLANE 3
#define COPY_BACK	4

#define AD_RANDOM 1
#define AD_COPYBACK 2
#define AD_TWOPLANE 4
#define AD_INTERLEAVE 8
#define AD_TWOPLANE_READ 16

#define READ 1
#define WRITE 0

#define WL_THRESHOLD 1.1
#define BRT 38000

/* Simulator states for channels, chips and subrequests. */

#define CHANNEL_IDLE 000
#define CHANNEL_C_A_TRANSFER 3
#define CHANNEL_GC 4           
#define CHANNEL_DATA_TRANSFER 7
#define CHANNEL_TRANSFER 8
#define CHANNEL_UNKNOWN 9

#define CHIP_IDLE 100
#define CHIP_WRITE_BUSY 101
#define CHIP_READ_BUSY 102
#define CHIP_C_A_TRANSFER 103
#define CHIP_DATA_TRANSFER 107
#define CHIP_WAIT 108
#define CHIP_ERASE_BUSY 109
#define CHIP_COPYBACK_BUSY 110
#define UNKNOWN 111

#define SR_WAIT 200                 
#define SR_R_C_A_TRANSFER 201
#define SR_R_READ 202
#define SR_R_DATA_TRANSFER 203
#define SR_W_C_A_TRANSFER 204
#define SR_W_DATA_TRANSFER 205
#define SR_W_TRANSFER 206
#define SR_COMPLETE 299

#define CPU_IDLE 700
#define CPU_BUSY 701

#define REQUEST_IN 300  // Request arrival event.
#define OUTPUT 301  // Request completion event.
#define GC_WAIT 400
#define GC_ERASE_C_A 401
#define GC_COPY_BACK 402
#define GC_COMPLETE 403
#define GC_INTERRUPT 0
#define GC_UNINTERRUPT 1
#define GC_FAST_UNINTERRUPT 1700
#define GC_FAST_UNINTERRUPT_EMERGENCY 1701
#define GC_FAST_UNINTERRUPT_IDLE 1702
#define DR_STATE_RECIEVE 1800
#define DR_STATE_OUTPUT 1801
#define DR_STATE_NULL 1802

#define CHANNEL(lsn) (lsn&0x0000)>>16      
#define chip(lsn) (lsn&0x0000)>>16 
#define die(lsn) (lsn&0x0000)>>16 
#define PLANE(lsn) (lsn&0x0000)>>16 
#define BLOKC(lsn) (lsn&0x0000)>>16 
#define PAGE(lsn) (lsn&0x0000)>>16 
#define SUBPAGE(lsn) (lsn&0x0000)>>16  

#define PG_SUB 0xffffffff			

/* Return codes used by simulator operations. */
#define TRUE		1
#define FALSE		0
#define SUCCESS		1
#define FAILURE		0
#define ERROR		-1
#define INFEASIBLE	-2
#define OVERFLOW	-3

//**************************
#define SUCCESS_LSB 1
#define SUCCESS_MSB 2
#define SUCCESS_CSB 3
#define TARGET_LSB 0
#define TARGET_CSB 1
#define TARGET_MSB 2
//**************************

typedef int Status;     

struct ac_time_characteristics{
	int tPROG;     //program time
	int tDBSY;     //bummy busy time for two-plane program
	int tBERS;     //block erase time
	int tCLS;      //CLE setup time
	int tCLH;      //CLE hold time
	int tCS;       //CE setup time
	int tCH;       //CE hold time
	int tWP;       //WE pulse width
	int tALS;      //ALE setup time
	int tALH;      //ALE hold time
	int tDS;       //data setup time
	int tDH;       //data hold time
	int tWC;       //write cycle time
	int tWH;       //WE high hold time
	int tADL;      //address to data loading time
	int tR;        //data transfer from cell to register
	int tAR;       //ALE to RE delay
	int tCLR;      //CLE to RE delay
	int tRR;       //ready to RE low
	int tRP;       //RE pulse width
	int tWB;       //WE high to busy
	int tRC;       //read cycle time
	int tREA;      //RE access time
	int tCEA;      //CE access time
	int tRHZ;      //RE high to output hi-z
	int tCHZ;      //CE high to output hi-z
	int tRHOH;     //RE high to output hold
	int tRLOH;     //RE low to output hold
	int tCOH;      //CE high to output hold
	int tREH;      //RE high to output time
	int tIR;       //output hi-z to RE low
	int tRHW;      //RE high to WE low
	int tWHR;      //WE high to RE low
	int tRST;      //device resetting time
	int tPROG_L;   //program time for LSB page
	int tPROG_C;   //program time for CSB page
	int tPROG_M;   //program time for MSB page
	int t_R_L;   //READ time for LSB page
	int t_R_L1;
	int t_R_L2;
	int t_R_L3;
	int t_R_C;   //READ time for CSB page
	int t_R_C1;
	int t_R_C2;
	int t_R_C3;
	int t_R_M;   //READ time for MSB page
	int t_R_M1;
	int t_R_M2;
	int t_R_M3;
};

struct StripeReq{  // Request metadata for a stripe member.
	unsigned int lpn;
	unsigned int lpnCount;
	unsigned int state;
	unsigned int sub_size;
	unsigned int full_page;
	struct request *req;  // Parent request.
    struct sub_request * sub;
    int channel;
};

struct Stripe{
	unsigned int check;
	unsigned  int checkChange;
	unsigned int all;
	unsigned int now;
	unsigned int checkLpn;
	unsigned int checkStart;
	unsigned long long allStripe;
	unsigned long long nowStripe;
	struct StripeReq *req;  // Requests staged for the stripe.
    int pos;
};	

enum{
	INVAIL_DRAID = -1,
	VAIL_DRAID = 0,
	CHECK_RAID = 1,
	WILLCHANGE_RAID = 2,
};

struct RaidInfo{  // Per-stripe data-page and parity metadata.
	unsigned int* lpn;
	unsigned int changeState;
	int* check;
	unsigned char allChange;
	unsigned char nowChange;
	unsigned char using;
	unsigned char readFlag;
	int PChannel;  // Channel holding parity.
	struct local* location;  // Physical location of the parity page.
	int *changeQueuePos;
    int PChip;
};

struct channelInfo {
	unsigned int numPE;  // Program/erase count for this channel.
	unsigned int numRead;  // Reads in the observation window.
	unsigned int numWrite;  // Writes in the observation window.
};

struct pre_write_subs{  // Writes staged until the parity update.
    unsigned lpn;
    unsigned sub_size;
    unsigned state;
    struct request *req;
    unsigned int operation;
    int target_page_type;
    unsigned long long stripe;
    int repeat_data;
    unsigned long long begin_time;
};

struct patch_info{
    int raidID;
    int current_change;
    int target_change;
    int patch_count;
    int temp_store_ssd1;
    int temp_store_ssd2;
    unsigned long long begin_time;
    struct sub_request ** change_sub;
    struct sub_request *last_sub;
    int  last_sub_id;
    int *completed_sub_flag;
    struct sub_request *copy_sub;
};

// Pair of indices returned by the buffer selection routines.
struct MinTwoIndices {
    int first;  // Index of the first selected entry.
    int second; // Index of the second selected entry.
};

struct Host_Trans_Queue{
    struct sub_request * host_queue_head;
    struct sub_request * host_queue_tail;
    int queue_length;
};

struct New_Write_Sub{
    struct sub_request * new_write_head;
    struct sub_request * new_write_tail;
    int queue_length;
};

struct Temp_new_sub{
    struct sub_request * new_write_head;
    struct sub_request * new_write_tail;
    int queue_length;
};

struct crowded_new_write_sub{
    int current_crowded_sub_count;
    int same_crowded_sub_count;
    struct crowded_new_write_sub *next_crowded_info;
};

struct ssd_info{
    unsigned long long firstTime_;
	double ssd_energy;                   // Total energy consumed by the SSD.
	int64_t current_time;                // Current simulation time.
	int64_t next_request_time;
	unsigned int real_time_subreq;       // Number of pending real-time subrequests used to distribute writes across channels.
	int flag;
	int active_flag;                     // Set when an active write requires the simulator to advance time.
	unsigned int page;

	unsigned int token;                  // Channel token used for placement.
	unsigned int gc_request;             // Number of pending garbage collection requests.

	unsigned int write_request_count;    // Number of completed host writes.
	unsigned int read_request_count;     // Number of completed host reads.
	unsigned long long  write_avg;                   // Accumulated write response time.
    unsigned long long read_avg;                    // Accumulated read response time.
	//================================================
	int time_day;
	unsigned int performance_mode;
	unsigned int max_queue_depth;
	unsigned int write_request_count_l;
	unsigned int newest_write_request_count;
	unsigned int newest_read_request_count;
	int64_t newest_write_avg;
	int64_t write_avg_l;
	int64_t newest_write_avg_l;
	int64_t newest_read_avg;
	unsigned long completed_request_count;
	unsigned long total_request_num;
	unsigned int moved_page_count;
	unsigned int idle_fast_gc_count;
	unsigned int last_write_lat;
	unsigned int last_ten_write_lat[10];
	unsigned int write_lat_anchor;

	unsigned int newest_write_request_completed_with_same_type_pages;
	unsigned int newest_req_with_msb;
	unsigned int newest_req_with_csb;
	unsigned int newest_req_with_lsb;

	unsigned int newest_write_request_num_l;
	unsigned int newest_write_request_completed_with_same_type_pages_l;
	unsigned int newest_req_with_msb_l;
	unsigned int newest_req_with_csb_l;
	unsigned int newest_req_with_lsb_l;
    int speed_up;

	//================================================

	unsigned int min_lsn;
	unsigned int max_lsn;
	unsigned long read_count;
	unsigned long program_count;
	unsigned long erase_count;
	unsigned long direct_erase_count;
	unsigned long copy_back_count;
	unsigned long m_plane_read_count;
	unsigned long m_plane_prog_count;
	unsigned long interleave_count;
	unsigned long interleave_read_count;
	unsigned long inter_mplane_count;
	unsigned long inter_mplane_prog_count;
	unsigned long interleave_erase_count;
	unsigned long mplane_erase_conut;
	unsigned long interleave_mplane_erase_count;
	unsigned long gc_copy_back;
	unsigned long write_flash_count;     // Number of flash writes.
	unsigned long sub_request_success;
	unsigned long sub_request_all;
	//=============================================================
	unsigned long write_lsb_count;
	unsigned long write_msb_count;
	unsigned long write_csb_count;
	unsigned long newest_write_lsb_count;
	unsigned long newest_write_msb_count;
	unsigned long newest_write_csb_count;
	unsigned long fast_gc_count;
	int64_t basic_time;
	unsigned long free_lsb_count;
	unsigned long free_csb_count;
	unsigned long free_msb_count;
	//=============================================================
	
	unsigned long waste_page_count;      // Pages skipped to satisfy flash placement constraints.
	float ave_read_size;
	float ave_write_size;
	unsigned int request_queue_length;
	unsigned int update_read_count;      // Reads issued to preserve sectors during update writes.

	char parameterfilename[30];
	char tracefilename[60];
	char outputfilename[30];
	char statisticfilename[60];
	char statisticfilename2[30];

	FILE * raidOutfile;
	FILE * gcCreateRequest;
	FILE * gcIntervalFile;
	FILE * outputfile;
	FILE * tracefile;
	FILE * statisticfile;
    FILE * motivate1;
    FILE * motivate3;
    FILE * tailFile;

    struct parameter_value *parameter;   // Simulation parameters loaded from the parameter file.
	struct dram_info *dram;
	struct request *request_tail;	     // the tail of the request queue
	struct sub_request *subs_w_head;     // Global queue of writes awaiting channel assignment.
	struct sub_request *subs_w_tail;
	struct channel_info *channel_head;   // Array of channel descriptors.
    struct request *request_queue;       //dynamic request queue
	unsigned int page_move_count;        //page move in gc
	unsigned int wl_page_move_count;     //page move in wl
	unsigned int rr_page_move_count;

	struct block_update_table* block_update;// Table tracking block updates.
	struct block_update_table* block_update_current;// Current position in the block update table.
	float total_erase_count;              // Total erase count.



	unsigned int wl_request;

	int rr_erase_count;
	int wl_erase_count;
	int normal_erase;
	int same_block_flag;

	/*add for count invaild pageby winks*/
	unsigned long invaild_page_of_all;
	unsigned long invaild_page_of_change;
	unsigned long frequently_count;
	unsigned long Nofrequently_count;
	unsigned long counttmp1;

	unsigned long long *page2Trip;
	struct RaidInfo *trip2Page;
	struct Stripe stripe;
	struct request *raidReq;
	unsigned long long raidWriteCount[2];
	
	unsigned int chipToken;
	unsigned int channelToken;
	
	int cpu_current_state;                  //channel has serveral states, including idle, command/address transfer,data transfer,unknown
	int cpu_next_state;
	int64_t cpu_next_state_predict_time;
	
	unsigned long long read1;
	unsigned long long read2;
	unsigned long long read3;
	unsigned long long read4;
	unsigned long long pageMoveRaid;
	unsigned long long parityChange;

	unsigned long long allPage;
	unsigned long long *chipWrite;
	unsigned long long *chipGc;
	unsigned long long allUsedPage;
	unsigned long long gcInterval128;
	unsigned long long gcInterval256;

	unsigned long long *preRequestArriveTime;
	int preRequestArriveTimeIndex;
	int preRequestArriveTimeIndexMAX;

	unsigned long long recoveryTime;
	unsigned long long raidBaseJ;

	unsigned long long needRecoveryAll;
	unsigned long long needRecoveryInvalid;

	unsigned long long  *channelWorkload;

	unsigned long long *preSubWriteLpn;
	int preSubWriteLen;
	int preSubWriteNowPos;
	int getPpnCount;
	unsigned long long *dataPlace;
	unsigned long long allBlockReq;

    int complete_sub_in_patch;
    int complete_sub_count;
    struct pre_write_subs *PreWriteSub;  // Working set of staged writes for parity processing.
    int PreWriteSubLenth;
    int patch_complete;    // Set when the batch is ready to process.
    int patchs;
    struct patch_info *stripe_patchs;  // Batches waiting for their final subrequest.
    int complete_patch;
    int create_patch;
    unsigned long long write_response_time;  // Accumulated write response time accounted for at stripe updates.
    struct request* processing_req;
    struct Host_Trans_Queue * host_queue;
    unsigned int *buffer_pop_sub_count;
    int raid_lpn_pos;
    unsigned int *create_raid_lpn;
    struct sub_request* last_sub;
    unsigned int patch_count;
    struct local *local;
    unsigned int sub_ID;
    unsigned long long *page2Channel;
    unsigned long long *page2Chip;
    unsigned int ssd1_count;
    unsigned int ssd2_count;
    unsigned int ssd3_count;
    unsigned int ssd4_count;
    int crowded_flag;
    struct sub_request *sub;
    struct New_Write_Sub new_write_sub;
    int new_write_flag;
    struct Temp_new_sub temp_new_sub;
    int count;
    int buffer_ratio;
    int ssd1_patch_count;
    int ssd2_patch_count;
    int ssd3_patch_count;
    int ssd4_patch_count;
    unsigned int new_write_time;
    unsigned int update_write_time;
    unsigned int new_write_count;
    unsigned int update_write_count;
    long int max_ssd1;
    long int max_ssd2;
    long int max_ssd3;
    long int max_ssd4;
    struct sub_request *waiting_sub_head;
    struct sub_request *waiting_sub_tail;
    unsigned int channel_count;
    int ssd1_process_count;
    int ssd2_process_count;
    int ssd3_process_count;
    int ssd4_process_count;
    int64_t ssd1_process_time_start;
    int64_t ssd2_process_time_start;
    int64_t ssd3_process_time_start;
    int64_t ssd4_process_time_start;
    int64_t ssd1_process_time_end;
    int64_t ssd2_process_time_end;
    int64_t ssd3_process_time_end;
    int64_t ssd4_process_time_end;
    int64_t ssd1_process_speed;
    int64_t ssd2_process_speed;
    int64_t ssd3_process_speed;
    int64_t ssd4_process_speed;
    int64_t process_new_write_time;
    int64_t process_new_write_speed;
    int process_new_write_count;
    int up_count;
    unsigned int temp_count;
    unsigned process_count;
    int64_t new_write_complete_time;
    struct sub_request **processing_sub;
    int ssd_num;
    int trigger_count;
    int update_sector;
    struct sub_request *backup_sub_head;
    struct sub_request *backup_sub_tail;
    struct sub_request *temp_sub;
    int backup_sub_length;
    int64_t save_time;
    int64_t save_sub_count;
	int64_t round_time;
	int64_t total_blocked_time;
	unsigned int req_count;
	unsigned long long *footPrint_page;
	unsigned long long footPrint_count;
	unsigned long long new_page_count;
    //motivation3
    int mo3[4];
    FILE *dram_file;
    int window_record;
    int circle_times;
};

struct wl_table {
	unsigned int selected_channel;
	unsigned int selected_chip;
	unsigned int selected_die;
	unsigned int selected_plane;
	unsigned int selected_block;
	int selected_block_flag;    // Distinguishes a hot-data block (90% hot data) from a cold-data block (10% hot data).
	unsigned int channel;
	unsigned int chip;
	unsigned int die;
	unsigned int plane;
	unsigned int block;
	struct wl_table* next;
};


struct block_erase_count {
	unsigned int channel;
	unsigned int chip;
	unsigned int die;
	unsigned int plane;
	unsigned int block;
	unsigned int erase_count;
	int update_flag;        //1 update recently, 0 not update recently.
	struct block_erase_count* next;
};

struct channel_info{
	int chip;                            // Number of chips attached to this channel.
	unsigned long read_count;
	unsigned long program_count;
	unsigned long erase_count;
	unsigned int token;                  // Chip selection token.

	//***************************************
	unsigned long fast_gc_count;
	//***************************************
	int current_state;                   //channel has serveral states, including idle, command/address transfer,data transfer,unknown
	int next_state;
	int64_t current_time;                // Time of the current state transition.
	int64_t next_state_predict_time;     //the predict time of next state, used to decide the sate at the moment

	struct event_node *event;
	struct sub_request *subs_r_head;     // Head of the channel's read queue.
	struct sub_request *subs_r_tail;     // Tail of the channel's read queue.
	struct sub_request *subs_w_head;     // Head of the channel's write queue.
	struct sub_request *subs_w_tail;     // Tail of the channel's write queue.
	struct gc_operation *gc_command;     // GC operation tracked by this channel.
	struct chip_info *chip_head;
	/*add by winks*/
	struct gc_operation *last_gc_command;     // GC operation tracked by this channel.
	int gc_req_nums;

    int gc_queue_length;
    int write_queue_length;
    int read_queue_length;
    struct sub_request *copy_queue_head;
    struct sub_request *copy_queue_tail;
	unsigned long read_num;
};


struct chip_info{
	unsigned int die_num;               // Number of dies in the chip.
	unsigned int plane_num_die;         //indicate how many planes in a die
	unsigned int block_num_plane;       //indicate how many blocks in a plane
	unsigned int page_num_block;        //indicate how many pages in a block
	unsigned int subpage_num_page;      //indicate how many subpage in a page
	unsigned int ers_limit;             // Erase-cycle limit for the chip.
	unsigned int token;                 // Die selection token.
	
	int current_state;                  //channel has serveral states, including idle, command/address transfer,data transfer,unknown
	int next_state;
	int64_t current_time;               // Time of the current state transition.
	int64_t next_state_predict_time;    //the predict time of next state, used to decide the sate at the moment
 
	unsigned long read_count;           //how many read count in the process of workload
	unsigned long program_count;
	unsigned long erase_count;

	//***************************************
	unsigned long fast_gc_count;
	//***************************************

    struct ac_time_characteristics ac_timing;  
	struct die_info *die_head;
};


struct die_info{

	unsigned int token;                 // Plane selection token.
	struct plane_info *plane_head;
	
};


struct plane_info{
	int add_reg_ppn;                    // Physical page number in the plane's address register.
	unsigned int free_page;             // Number of free pages in the plane.
	unsigned int ers_invalid;           // Invalid blocks tracked by this plane.
	unsigned int active_block;          // Current block for page allocation in the plane.
	//********************************
	unsigned int free_lsb_num;
	unsigned int active_lsb_block;
	unsigned int active_csb_block;
	unsigned int active_msb_block;
	//********************************
	int can_erase_block;                // Block selected for GC, or -1 if none is eligible.
	struct direct_erase *erase_node;    // List of fully invalid blocks eligible for direct erase.
	//*****************************************
	struct direct_erase *fast_erase_node;
	//*****************************************
	struct blk_info *blk_head;
	int64_t invaild_time;
	unsigned int gc_count;
};


struct blk_info{
	unsigned int erase_count;     // Number of block erases.
	unsigned int free_page_num;
	unsigned int invalid_page_num;
	int last_write_page;
	struct page_info *page_head;
	//=====================================================
	unsigned int free_lsb_num;
	unsigned int free_msb_num;
	unsigned int free_csb_num;
	unsigned int invalid_lsb_num;
	int last_write_lsb;
	int last_write_msb;
	int last_write_csb;
	int fast_erase;
	unsigned int fast_gc_count;
	unsigned int dr_state;
	unsigned int read_counts;
	unsigned int read_count;
	//=====================================================
	/*add by winks*/
	unsigned long changed_count;
	unsigned char write_frequently; // 0 is no, 1 is yes;

};


struct page_info{                      // The LPN identifies the stored page. Sector masks distinguish valid, free and invalid data.
	int valid_state;                   //indicate the page is valid or invalid
	unsigned int free_state;                    //each bit indicates the subpage is free or occupted. 1 indicates that the bit is free and 0 indicates that the bit is used
	unsigned int lpn;                 
	unsigned int written_count;        // Number of times the page has been programmed.
	unsigned int dadicate;             //0 least, 1 mid, 2 max
	unsigned int read_count;
	long long raidID;
};

struct buffer_free_sector{
    int buffer_num;
    unsigned int free_sector;
};

struct dram_info{
	unsigned int dram_capacity;
    unsigned int SSD1_capacity;
    unsigned int SSD2_capacity;
    unsigned int SSD3_capacity;
    unsigned int SSD4_capacity;
	int64_t current_time;

	struct dram_parameter *dram_paramters;      
	struct map_info *map;
	//struct buffer_info *buffer; 
	
	struct buffer_info_Hash *buffer;
    struct buffer_info_Hash *SSD1_buffer;
    struct buffer_info_Hash *SSD2_buffer;
    struct buffer_info_Hash *SSD3_buffer;
    struct buffer_info_Hash *SSD4_buffer;

    struct buffer_free_sector *buffer_free_sectors;
};


/* Each cached page belongs to a hash bucket and to the buffer's LRU list. */
typedef struct buffer_group{
	HASH_NODE node;  // Keep this first so a hash node can be cast to its buffer entry.
	struct buffer_group *LRU_link_next;	// next node in LRU list
	struct buffer_group *LRU_link_pre;	// previous node in LRU list

	unsigned int group;                 //the first data logic sector number of a group stored in buffer 
	unsigned int stored;                //indicate the sector is stored in buffer or not. 1 indicates the sector is stored and 0 indicate the sector isn't stored.EX.  00110011 indicates the first, second, fifth, sixth sector is stored in buffer.
	unsigned int dirty_clean;           //it is flag of the data has been modified, one bit indicates one subpage. EX. 0001 indicates the first subpage is dirty
	int flag;			                //indicates if this node is the last 20% of the LRU list	
	unsigned int read_count;

    struct sub_request *sub;  // Subrequest associated with this entry.
    int channel;  // Channel assigned to the cached page.
    int first_write;  // Set on the first write to this LPN.
}buf_node;


struct dram_parameter{
	float active_current;
	float sleep_current;
	float voltage;
	int clock_time;
};


struct map_info{
	struct entry *map_entry;  // Indexed by logical page number.
	struct buffer_info *attach_info;	// info about attach map
};


struct controller_info{
	unsigned int frequency;             // Controller clock frequency.
	int64_t clock_time;                 // Controller clock period.
	float power;                        // Controller power consumption.
};


struct request{
	int64_t time;  // Arrival time in the trace.
	unsigned int lsn;  // Starting logical sector.
	unsigned int size;  // Length in sectors.
	unsigned int operation;  // Host operation, READ or WRITE.

	/*************************/
	unsigned int priority;  // Request priority.
	/*************************/

	unsigned int* need_distr_flag;
	unsigned int complete_lsn_count;   //record the count of lsn served by buffer

	int distri_flag;		           // indicate whether this request has been distributed already

	int64_t begin_time;
	int64_t response_time;
	double energy_consumption;  // Energy consumed by the request.

	struct sub_request *subs;  // Subrequests belonging to this request.
	struct request *next_node;  // Next request in the queue.
	unsigned int all;
	unsigned int now;
	unsigned char completeFlag;
	unsigned char MergeFlag;

	unsigned int parityCount;
    int64_t patch_req_response_time;
    int processed_flag;
    int now_sub_count;
    unsigned int temp_time;
    int new_write_flag;
    struct sub_request *lastest_process_sub;
    int backup_sub_count;
    int backup_sub_total_count;
    struct sub_request *last_sub_of_new_write;
    int backup_write_flag;
    struct crowded_new_write_sub *crowded_sub_head;
    struct crowded_new_write_sub *crowded_sub_tail;
    int64_t last_sub_complete_time;
    int64_t pre_complete_time;
	int last_complete_ssd;
};


struct sub_request{
	unsigned int lpn;  // Logical page number.
	unsigned int ppn;  // Physical page number.
	unsigned int operation;  // Flash operation, READ or WRITE.
	int size;

	unsigned int current_state;  // Current subrequest state.
	int64_t current_time;
	unsigned int next_state;
	int64_t next_state_predict_time;
	 unsigned int state;  // Mask of sectors covered by this subrequest.


	int64_t begin_time;  // Time when service began.
	int64_t complete_time;  // Time when service completed.

	struct local *location;  // Physical flash coordinates.
	struct sub_request *next_subs;  // Next subrequest in the parent request's list.
	struct sub_request *next_node;  // Next subrequest in the scheduling queue.
	struct sub_request *update;  // Read needed to preserve sectors during an update write.

	//*****************************************
	unsigned int target_page_type;
	unsigned int allocated_page_type;   //0 for lsb page, 1 for msb page;
	//*****************************************

	/*add for flag write freqently*/
	unsigned char write_freqently; // 0: no, 1:yes;
	unsigned char readXorFlag;
	unsigned int readRaidLpn;
	unsigned int readRaidLpnState;

	unsigned int raidNUM;
	unsigned char emergency;
	unsigned int pChangeCount;
	struct request *req;

    int first_write;  // Set on the first write to this LPN.
    int patch;  // Patch containing this subrequest.
    int pop_patch;  // Patch whose insertion caused the eviction.
    int check_sub;  // Identifies a parity subrequest.
    int last_sub;  // Last subrequest in the batch.
    int completed_state;
    int additional_flag;
    struct sub_request *pop_sub;  // Subrequest evicted when this one entered the buffer.
    int new_write_last_sub;  // Last new write in its patch.
    int sub_id;
    int pop_sub_id;
    int new_write;
    struct sub_request *host_queue_next;
    int host_queue_pos;
    int channel_queue_pos;
    int first;
    int second;
    struct sub_request *crowded_next;
    unsigned int backup_sub_state;
    int waiting_processing_sub_count;
    int waiting_process_flag;
    int64_t predict_time;
    int processing_flag;
    int update_flag;
    struct sub_request *next_backup_sub;
    struct sub_request *next_processing_back_sub;
    int backup_flag;
    struct sub_request *backup_sub;
    struct sub_request *prototype_sub;
	int parity_flag;
};


/* An event queued for a predicted simulation time. */
struct event_node{
	int type;  // Event type.
	int64_t predict_time;  // Predicted event time.
	struct event_node *next_node;
	struct event_node *pre_node;
};

struct parameter_value{
	unsigned int chip_num;  // Total number of chips.
	unsigned int dram_capacity;  // DRAM capacity in bytes.
	unsigned int cpu_sdram;         // SDRAM capacity assigned to the CPU.

	unsigned int channel_number;  // Number of flash channels.
	unsigned int chip_channel[100];  // Chip count for each channel.

	unsigned int die_chip;    
	unsigned int plane_die;
	unsigned int block_plane;
	unsigned int page_block;
	unsigned int subpage_page;

	unsigned int page_capacity;
	unsigned int subpage_capacity;

	/* Turbo programming parameters. */
	unsigned int turbo_mode;        //0 for off, 1 for always on, 2 for conditional on
	unsigned int turbo_mode_factor;
	unsigned int turbo_mode_factor_2;
	unsigned int lsb_first_allocation;
	unsigned int fast_gc;			// Fast garbage collection setting.
	float fast_gc_thr_1;
	float fast_gc_filter_1;
	float fast_gc_thr_2;
	float fast_gc_filter_2;
	float fast_gc_filter_idle;
	float dr_filter;
	unsigned int dr_switch;
	unsigned int dr_cycle;
	/*************************************************************/

	unsigned int ers_limit;         // Maximum number of erase cycles.
	int address_mapping;            // Address mapping scheme (1 page, 2 block, 3 FAST).
	int wear_leveling;              // Wear-leveling setting.
	int gc;                         // Garbage collection setting.
	int clean_in_background;        // Background cleaning setting.
	int alloc_pool;                 // Scope of the allocation pool and its active blocks (plane, die, chip or channel).
	float overprovide;
	float gc_threshold;             // Free-space threshold for starting garbage collection.

	double operating_current;       // NAND operating current in microamps.
	double supply_voltage;	
	double dram_active_current;     //cpu sdram work current   uA
	double dram_standby_current;    //cpu sdram work current   uA
	double dram_refresh_current;    //cpu sdram work current   uA
	double dram_voltage;            //cpu sdram work voltage  V

	int buffer_management;          //indicates that there are buffer management or not
	int scheduling_algorithm;       // Scheduling algorithm (1 selects FCFS).
	float quick_radio;
	int related_mapping;

	unsigned int time_step;
	unsigned int small_large_write; //the threshould of large write, large write do not occupt buffer, which is written back to flash directly

	int striping;                   // Set to 1 to enable striping.
	int interleaving;
	int pipelining;
	int threshold_fixed_adjust;
	int threshold_value;
	int active_write;               // Set to 1 to enable active writes.
	float gc_hard_threshold;        // Free-space threshold for mandatory garbage collection.
	int allocation_scheme;          // Allocation scheme (0 dynamic, 1 static).
	int static_allocation;          // Static placement policy.
	int dynamic_allocation;         // Dynamic placement policy.
	int advanced_commands;  
	int ad_priority;                //record the priority between two plane operation and interleave operation
	int ad_priority2;               //record the priority of channel-level, 0 indicates that the priority order of channel-level is highest; 1 indicates the contrary
	int greed_CB_ad;                //0 don't use copyback advanced commands greedily; 1 use copyback advanced commands greedily
	int greed_MPW_ad;               //0 don't use multi-plane write advanced commands greedily; 1 use multi-plane write advanced commands greedily
	int aged;                       // Set to 1 to simulate an aged SSD.
	float aged_ratio; 
	int queue_length;               // Maximum host request queue length.

	struct ac_time_characteristics time_characteristics;
};

/* Page-level logical-to-physical mapping. */
struct entry{                       
	unsigned int pn;  // Mapped physical page number.
	unsigned int state;  // Bitmap of valid sectors in this mapping.
};


struct local{          
	unsigned int channel;
	unsigned int chip;
	unsigned int die;
	unsigned int plane;
	unsigned int block;
	unsigned int page;
	unsigned int sub_page;
};


struct gc_info{
	int64_t begin_time;            // Time at which GC began on the plane.
	int copy_back_count;    
	int erase_count;
	int64_t process_time;          // Time spent collecting this plane.
	double energy_consumption;     // Energy consumed by garbage collection on this plane.
};


struct direct_erase{
	unsigned int block;
	struct direct_erase *next_node;
};


/* Progress of a garbage collection operation queued on a channel. */
struct gc_operation{          
	unsigned int chip;
	unsigned int die;
	unsigned int plane;
	unsigned int block;  // Block selected for garbage collection.
	unsigned int page;  // Page at which to resume collection.
	unsigned int state;  // Current GC state.
	unsigned int priority;  // Scheduling priority.
	unsigned int wl_flag;
	struct gc_operation *next_node;
};

/*
*add by ninja
*used for map_pre function
*/
typedef struct Dram_write_map
{
	unsigned int state; 
}Dram_write_map;


struct ssd_info *initiation(struct ssd_info *);
struct parameter_value *load_parameters(char parameter_file[30]);
struct page_info * initialize_page(struct page_info * p_page);
struct blk_info * initialize_block(struct blk_info * p_block,struct parameter_value *parameter);
struct plane_info * initialize_plane(struct plane_info * p_plane,struct parameter_value *parameter );
struct die_info * initialize_die(struct die_info * p_die,struct parameter_value *parameter,long long current_time );
struct chip_info * initialize_chip(struct chip_info * p_chip,struct parameter_value *parameter,long long current_time );
struct ssd_info * initialize_channels(struct ssd_info * ssd );
struct dram_info * initialize_dram(struct ssd_info * ssd);

#endif

