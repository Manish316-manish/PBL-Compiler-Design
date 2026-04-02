#include <stdio.h>

// Same logic as a.c but with renamed variables and formatting changes.
int compute(int *arr, int len){
  int total=0;
  for(int k=0;k<len;k++){
    if(arr[k]%2==0){
      total = total + arr[k];
    }else{
      total = total + (arr[k]*2);
    }
  }
  return total;
}

int main(){
  int x[5]={1,2,3,4,5};
  printf("%d\n", compute(x,5));
  return 0;
}

