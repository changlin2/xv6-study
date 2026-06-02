#define __KERNEL__
#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "net.h"

// xv6's ethernet and IP addresses
static uint8 local_mac[ETHADDR_LEN] = { 0x52, 0x54, 0x00, 0x12, 0x34, 0x56 };
static uint32 local_ip = MAKE_IP_ADDR(10, 0, 2, 15);

// qemu host's ethernet address.
static uint8 host_mac[ETHADDR_LEN] = { 0x52, 0x55, 0x0a, 0x00, 0x02, 0x02 };

static struct spinlock netlock;

struct socket sockets[MAX_SOCKETS];

void
socket_init(void)
{
  for(int i = 0; i < MAX_SOCKETS; i++){ 
    sockets[i].bound = 0;
    sockets[i].port = 0;
    sockets[i].recv_head = sockets[i].recv_tail = sockets[i].recv_cnt = 0;
    for(int j = 0; j < RECV_QUEUE_SIZE; j++){
      sockets[i].recv_data[j] = 0;
      sockets[i].recv_len[j] = 0;
    }
  }
}

void
netinit(void)
{
  initlock(&netlock, "netlock");
  socket_init();
}


//
// bind(int port)
// prepare to receive UDP packets address to the port,
// i.e. allocate any queues &c needed.
//
uint64
sys_bind(void)
{
  //
  // Your code here.
  //
  int port;
  argint(0, &port);
  for(int i = 0; i < MAX_SOCKETS; i++){
    if(sockets[i].bound && sockets[i].port == port) return -1;
  }

  int idx = -1;
  for(int i = 0; i < MAX_SOCKETS; i++){
    if(!sockets[i].bound){
      idx = i;
      break;
    }
  }

  if(idx == -1) return -1;

  sockets[idx].bound = 1;
  sockets[idx].port = port;
  sockets[idx].recv_head = 0;
  sockets[idx].recv_tail = 0;
  sockets[idx].recv_cnt = 0;

  for(int i = 0; i < RECV_QUEUE_SIZE; i++){
    sockets[idx].recv_data[i] = 0;
    sockets[idx].recv_len[i] = 0;
  }

  initlock(&sockets[idx].lock, "sock");
  return 0;
}

//
// unbind(int port)
// release any resources previously created by bind(port);
// from now on UDP packets addressed to port should be dropped.
//
uint64
sys_unbind(void)
{
  //
  // Optional: Your code here.
  //

  return 0;
}

//
// recv(int dport, int *src, short *sport, char *buf, int maxlen)
// if there's a received UDP packet already queued that was
// addressed to dport, then return it.
// otherwise wait for such a packet.
//
// sets *src to the IP source address.
// sets *sport to the UDP source port.
// copies up to maxlen bytes of UDP payload to buf.
// returns the number of bytes copied,
// and -1 if there was an error.
//
// dport, *src, and *sport are host byte order.
// bind(dport) must previously have been called.
//
uint64
sys_recv(void)
{
  //
  // Your code here.
  //
  int dport, maxlen;
  uint64 src_addr, sport_addr, buf_addr;
  argint(0, &dport);
  argaddr(1, &src_addr);
  argaddr(2, &sport_addr);
  argaddr(3, &buf_addr);
  argint(4, &maxlen);

  struct socket *s = 0;

  for(int i = 0; i < MAX_SOCKETS; i++){
    if(sockets[i].bound && sockets[i].port == dport){
      s = &sockets[i];
      break;
    }
  }
  if(!s) return -1;

  acquire(&s->lock);

  while(s->recv_cnt == 0){
    sleep(s, &s->lock);
    // return -1;
  }

  int head = s->recv_head;
  char *block = s->recv_data[head];
  int total_len = s->recv_len[head];
  s->recv_head = (head + 1)%RECV_QUEUE_SIZE;
  s->recv_cnt--;
  release(&s->lock);
  
  if(total_len < 6){
    kfree(block);
    return -1;
  }

  uint src_ip;
  short src_port;
  memmove(&src_ip, block, 4);
  memmove(&src_port, block + 4, 2);
  char * payload = block + 6;
  int payload_len = total_len - 6;

  if(payload_len > maxlen)
    payload_len = maxlen;

  struct proc *p = myproc();
  if(copyout(p->pagetable, src_addr, (char*)&src_ip, 4) < 0||
     copyout(p->pagetable, sport_addr, (char*)&src_port, 2) < 0 ||
     copyout(p->pagetable, buf_addr, payload, payload_len) < 0){
      kfree(block);
      return -1;
     }
  
  kfree(block);
  return payload_len;

}

// This code is lifted from FreeBSD's ping.c, and is copyright by the Regents
// of the University of California.
static unsigned short
in_cksum(const unsigned char *addr, int len)
{
  int nleft = len;
  const unsigned short *w = (const unsigned short *)addr;
  unsigned int sum = 0;
  unsigned short answer = 0;

  /*
   * Our algorithm is simple, using a 32 bit accumulator (sum), we add
   * sequential 16 bit words to it, and at the end, fold back all the
   * carry bits from the top 16 bits into the lower 16 bits.
   */
  while (nleft > 1)  {
    sum += *w++;
    nleft -= 2;
  }

  /* mop up an odd byte, if necessary */
  if (nleft == 1) {
    *(unsigned char *)(&answer) = *(const unsigned char *)w;
    sum += answer;
  }

  /* add back carry outs from top 16 bits to low 16 bits */
  sum = (sum & 0xffff) + (sum >> 16);
  sum += (sum >> 16);
  /* guaranteed now that the lower 16 bits of sum are correct */

  answer = ~sum; /* truncate to 16 bits */
  return answer;
}

//
// send(int sport, int dst, int dport, char *buf, int len)
//
uint64
sys_send(void)
{
  struct proc *p = myproc();
  int sport;
  int dst;
  int dport;
  uint64 bufaddr;
  int len;

  argint(0, &sport);
  argint(1, &dst);
  argint(2, &dport);
  argaddr(3, &bufaddr);
  argint(4, &len);

  int total = len + sizeof(struct eth) + sizeof(struct ip) + sizeof(struct udp);
  if(total > PGSIZE)
    return -1;

  char *buf = kalloc();
  if(buf == 0){
    printf("sys_send: kalloc failed\n");
    return -1;
  }
  memset(buf, 0, PGSIZE);

  struct eth *eth = (struct eth *) buf;
  memmove(eth->dhost, host_mac, ETHADDR_LEN);
  memmove(eth->shost, local_mac, ETHADDR_LEN);
  eth->type = htons(ETHTYPE_IP);

  struct ip *ip = (struct ip *)(eth + 1);
  ip->ip_vhl = 0x45; // version 4, header length 4*5
  ip->ip_tos = 0;
  ip->ip_len = htons(sizeof(struct ip) + sizeof(struct udp) + len);
  ip->ip_id = 0;
  ip->ip_off = 0;
  ip->ip_ttl = 100;
  ip->ip_p = IPPROTO_UDP;
  ip->ip_src = htonl(local_ip);
  ip->ip_dst = htonl(dst);
  ip->ip_sum = in_cksum((unsigned char *)ip, sizeof(*ip));

  struct udp *udp = (struct udp *)(ip + 1);
  udp->sport = htons(sport);
  udp->dport = htons(dport);
  udp->ulen = htons(len + sizeof(struct udp));

  char *payload = (char *)(udp + 1);
  if(copyin(p->pagetable, payload, bufaddr, len) < 0){
    kfree(buf);
    printf("send: copyin failed\n");
    return -1;
  }

  e1000_transmit(buf, total);

  return 0;
}

void
ip_rx(char *buf, int len)
{
  // don't delete this printf; make grade depends on it.
  static int seen_ip = 0;
  if(seen_ip == 0)
    printf("ip_rx: received an IP packet\n");
  seen_ip = 1;

  //
  // Your code here.
  //
  char *ip_buf = buf + sizeof(struct eth);
  struct ip *ip = (struct ip*)ip_buf;
  int version = (ip->ip_vhl >> 4) & 0xF;
  int ip_hlen = (ip->ip_vhl & 0xF) * 4;

  if(version != 4 || ip_hlen < 20){
    kfree(buf);
    return; 
  }

  if(ip->ip_p != 17){
    kfree(buf);
    return;
  }

  if(len < sizeof(struct eth) + ip_hlen + 8){
    kfree(buf);
    return;
  }
  struct udp *udp = (struct udp*)(ip_buf + ip_hlen);
  unsigned short dst_port = ntohs(udp->dport);
  unsigned short src_port = ntohs(udp->sport);
  unsigned short udp_len = ntohs(udp->ulen);
  if(udp_len < 8){
    kfree(buf);
    return;
  }
  int payload_len = udp_len - 8;
  char *payload = (char*)(udp + 1);

  struct socket *s = 0;
  for(int i = 0; i < MAX_SOCKETS; i++){
    if(sockets[i].bound && sockets[i].port == dst_port){
      s = &sockets[i];
      break;
    }
  }

  int total = 4 + 2 + payload_len;
  char *block = kalloc();

  if(!block){
    kfree(buf);
    return;
  }

  uint src_ip = ntohl(ip->ip_src);
  memmove(block, &src_ip, 4);
  memmove(block + 4, &src_port, 2);
  memmove(block + 6, payload, payload_len);
  
  if(!s){
    kfree(buf);
    kfree(block);
    return;
  }
  acquire(&s->lock);
  if(s->recv_cnt < RECV_QUEUE_SIZE){
    int tail = s->recv_tail;
    s->recv_data[tail] = block;
    s->recv_len[tail] = total;
    s->recv_tail = (tail + 1) % RECV_QUEUE_SIZE;
    s->recv_cnt++;
    kfree(buf);
    wakeup(s);
  }else{
    kfree(buf);
    kfree(block);
  }
  release(&s->lock);
}

//
// send an ARP reply packet to tell qemu to map
// xv6's ip address to its ethernet address.
// this is the bare minimum needed to persuade
// qemu to send IP packets to xv6; the real ARP
// protocol is more complex.
//
void
arp_rx(char *inbuf)
{
  static int seen_arp = 0;

  if(seen_arp){
    kfree(inbuf);
    return;
  }
  printf("arp_rx: received an ARP packet\n");
  seen_arp = 1;

  struct eth *ineth = (struct eth *) inbuf;
  struct arp *inarp = (struct arp *) (ineth + 1);

  char *buf = kalloc();
  if(buf == 0)
    panic("send_arp_reply");
  
  struct eth *eth = (struct eth *) buf;
  memmove(eth->dhost, ineth->shost, ETHADDR_LEN); // ethernet destination = query source
  memmove(eth->shost, local_mac, ETHADDR_LEN); // ethernet source = xv6's ethernet address
  eth->type = htons(ETHTYPE_ARP);

  struct arp *arp = (struct arp *)(eth + 1);
  arp->hrd = htons(ARP_HRD_ETHER);
  arp->pro = htons(ETHTYPE_IP);
  arp->hln = ETHADDR_LEN;
  arp->pln = sizeof(uint32);
  arp->op = htons(ARP_OP_REPLY);

  memmove(arp->sha, local_mac, ETHADDR_LEN);
  arp->sip = htonl(local_ip);
  memmove(arp->tha, ineth->shost, ETHADDR_LEN);
  arp->tip = inarp->sip;

  e1000_transmit(buf, sizeof(*eth) + sizeof(*arp));

  kfree(inbuf);
}

void
net_rx(char *buf, int len)
{
  struct eth *eth = (struct eth *) buf;

  if(len >= sizeof(struct eth) + sizeof(struct arp) &&
     ntohs(eth->type) == ETHTYPE_ARP){
    arp_rx(buf);
  } else if(len >= sizeof(struct eth) + sizeof(struct ip) &&
     ntohs(eth->type) == ETHTYPE_IP){
    ip_rx(buf, len);
  } else {
    kfree(buf);
  }
}
