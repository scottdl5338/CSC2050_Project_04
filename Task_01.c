

#define LINE_SIZE 2048

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

/* Splits "name url [seconds]" in place by overwriting separators*/
int parse_line(char* line, char** name, char** url, int* secs)
{
 *secs = 0;

 char* newline = strchr(line, '\n');
 if(newline != NULL)
 {
  *newline = '\0';
 }

 char* space1 = strchr(line, ' ');

 if(space1 == NULL)
 {
  return 0;
 }

 *space1 = '\0';
 *name = line;
 *url = space1 + 1;

 char* space2 = strchr(*url, ' ');
 if(space2 != NULL)
 {
  *space2 = '\0';
  *secs = strtol(space2 + 1, NULL,10);
 }

 return 1;
}

/* Runs in the child process: turns it into curl for one download.
 * A secs value of 0 means no time limit. Only exits here if execl fails. */
void run_download(char* name, char* url, int secs)
{
 char secs_text[16];

 if(secs > 0)
 {
  snprintf(secs_text, sizeof(secs_text), "%d", secs);
  execl("/usr/bin/curl", "curl", "-m", secs_text, "-o", name, "-s", url, NULL);
 }
 else
 {
  execl("/usr/bin/curl", "curl", "-o", name, "-s", url, NULL);
 }

 perror("execl");
 exit(1);
}

/* Waits for one child to finish (cleans up its process table entry)
 * and frees one running slot. Avoisd duplicate uses of code */
void reap_child(int* running)
{
 wait(NULL);
 (*running)--;
}

int main(int argc, char* argv[])
{
 /* Check the arguments and open the file of downloads */
 if(argc != 3)
 {
  printf("Error: Not the correct number of args\n");
  return 1;
 }

 int max_procs = strtol(argv[2], NULL,10);
 if (max_procs < 1)
 {
  printf("Error: Invalid number of max processes\n");
  return 1;
 }

 FILE* fp = fopen(argv[1],"r");
 if(fp == NULL)
 {
  perror("fopen");
  return 1;
 }
 char line[LINE_SIZE];
 int line_num = 0;
 int running = 0;

 /* Start one child per line, never more than max_procs at once */
 while(fgets(line,sizeof(line),fp) != NULL)
 {
  line_num++;

  char* name;
  char* url;
  int secs;

  if(!parse_line(line, &name, &url, &secs))
  {
   printf("Skiiping bad line #%d\n",line_num);
   continue;
  }

  if(running == max_procs)
  {
   reap_child(&running);
  }

  pid_t pid = fork();
  if(pid<0)
  {
   perror("fork");
   continue;
  }
  else if(pid == 0)
  {
   run_download(name, url, secs);
  }

  running++;
  printf("process %d processing line #%d\n", pid, line_num);
 }

 /* Wait for the children that are still running */
 while(running > 0)
 {
  reap_child(&running);
 }

 fclose(fp);
 return 0;
}
